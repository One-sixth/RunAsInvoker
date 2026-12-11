cmake_minimum_required(VERSION 3.5)

project(RunAsInvoker VERSION 0.1.0 LANGUAGES C CXX)

# WIN32 links as a GUI subsystem executable: no console window is ever created.
add_executable(RunAsInvoker WIN32 RunAsInvoker.cpp)

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)
