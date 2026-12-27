cmake_minimum_required(VERSION 3.21)
project(RiSPatcher VERSION 1.0.0 LANGUAGES CXX)

# alandtse's CommonLibSSE-NG (branch ng): one DLL for Skyrim SE/AE including 1.7.x.
set(COMMONLIB_DIR "F:/WorkSpace/CommonLibSSE-NG-alandtse" CACHE PATH "CommonLibSSE-NG checkout")
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${COMMONLIB_DIR}" CommonLibSSE EXCLUDE_FROM_ALL)
include("${COMMONLIB_DIR}/cmake/CommonLibSSE.cmake")

add_commonlibsse_plugin(${PROJECT_NAME} NAME "RiSPatcher" AUTHOR "CageTV" VERSION ${PROJECT_VERSION} SOURCES src/main.cpp)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
