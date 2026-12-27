cmake_minimum_required(VERSION 3.21)

# RiSPatcher.dll for Skyrim VR and 1.6.1130 and older: CharmedBaryon's CommonLibSSE-NG through vcpkg,
# the same sources as the SE/AE build in ../CMakeLists.txt.
project(RiSPatcher VERSION 1.0.0 LANGUAGES CXX)

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(${PROJECT_NAME} NAME "RiSPatcher" AUTHOR "CageTV" SOURCES ../src/main.cpp)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_compile_definitions(${PROJECT_NAME} PRIVATE RISP_LEGACY_COMMONLIB)
target_precompile_headers(${PROJECT_NAME} PRIVATE ../src/PCH.h)
