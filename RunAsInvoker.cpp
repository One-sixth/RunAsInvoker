// ShellAPI.h relies on EXTERN_C defined by Windows.h, so include Windows.h first.
#include <Windows.h>
#include <ShellAPI.h>

#include <cstdio>
#include <string>
#include <vector>

typedef int(WINAPI *MessageBoxTimeoutWFn)(HWND, LPCWSTR, LPCWSTR, UINT, WORD, DWORD);

static void ReportError(const wchar_t *message, DWORD error = 0)
{
    std::wstring full = message;
    if (error != 0)
    {
        wchar_t suffix[64];
        swprintf(suffix, 64, L"\nGetLastError = %lu", error);
        full += suffix;
    }

    OutputDebugStringW(L"RunAsInvoker: ");
    OutputDebugStringW(full.c_str());
    OutputDebugStringW(L"\n");

    // Persistent non-blocking channel for unattended launches.
    wchar_t temp_dir[MAX_PATH];
    DWORD length = GetTempPathW(MAX_PATH, temp_dir);
    if (length != 0 && length < MAX_PATH)
    {
        std::wstring log_path = std::wstring(temp_dir) + L"RunAsInvoker_error.log";
        FILE *file = _wfopen(log_path.c_str(), L"a");
        if (file)
        {
            SYSTEMTIME now;
            GetLocalTime(&now);
            fwprintf(file, L"%04u-%02u-%02u %02u:%02u:%02u  %ls\n",
                     now.wYear, now.wMonth, now.wDay,
                     now.wHour, now.wMinute, now.wSecond, full.c_str());
            fclose(file);
        }
    }

    // Visible but time-limited popup: an unattended launcher must not block forever.
    auto message_box_timeout = reinterpret_cast<MessageBoxTimeoutWFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "MessageBoxTimeoutW"));
    if (message_box_timeout)
    {
        message_box_timeout(nullptr, full.c_str(), L"RunAsInvoker",
                            MB_ICONERROR | MB_OK, 0, 5000);
    }
}

// Inverse of CommandLineToArgvW: reproduce Windows quoting rules verbatim.
static std::wstring QuoteArgument(const std::wstring &argument)
{
    std::wstring result;
    result.reserve(argument.size() + 2);
    result.push_back(L'"');

    size_t backslashes = 0;
    for (wchar_t c : argument)
    {
        if (c == L'\\')
        {
            ++backslashes;
            continue;
        }
        if (c == L'"')
        {
            result.append(backslashes * 2 + 1, L'\\');
            result.push_back(L'"');
        }
        else
        {
            result.append(backslashes, L'\\');
            result.push_back(c);
        }
        backslashes = 0;
    }
    // Backslashes immediately before the closing quote must be doubled.
    result.append(backslashes * 2, L'\\');
    result.push_back(L'"');
    return result;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
    {
        ReportError(L"Failed to parse the command line.");
        return 1;
    }

    if (argc < 2)
    {
        ReportError(L"Usage: RunAsInvoker.exe \"<path_to_executable>\" [arguments...]");
        LocalFree(argv);
        return 1;
    }

    if (!SetEnvironmentVariableW(L"__COMPAT_LAYER", L"RUNASINVOKER"))
    {
        ReportError(L"Failed to set __COMPAT_LAYER.", GetLastError());
        LocalFree(argv);
        return 1;
    }

    std::wstring command_line = QuoteArgument(argv[1]);
    for (int i = 2; i < argc; ++i)
    {
        command_line += L" ";
        command_line += QuoteArgument(argv[i]);
    }
    LocalFree(argv);

    // CreateProcessW may modify its command-line buffer, so pass a writable copy.
    std::vector<wchar_t> buffer(command_line.begin(), command_line.end());
    buffer.push_back(L'\0');

    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, nullptr, &si, &pi))
    {
        ReportError(L"Failed to start the executable.", GetLastError());
        return 1;
    }

    OutputDebugStringW(L"RunAsInvoker: subprocess started.\n");
    DWORD wait_result = WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    if (wait_result != WAIT_OBJECT_0)
    {
        ReportError(L"Failed to wait for the subprocess.",
                    wait_result == WAIT_FAILED ? GetLastError() : wait_result);
        return 1;
    }

    OutputDebugStringW(L"RunAsInvoker: subprocess exited.\n");
    return 0;
}
