cmake_minimum_required(VERSION 3.20)
project(htwos_data_service VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()

add_library(data_core src/recorder.cpp)
target_include_directories(data_core PUBLIC include)
target_link_libraries(data_core PUBLIC nlohmann_json::nlohmann_json)

add_executable(data_service_cpp src/main.cpp)
target_link_libraries(data_service_cpp PRIVATE data_core)
target_include_directories(data_service_cpp PRIVATE ${httplib_SOURCE_DIR})
htwos_target_common_includes(data_service_cpp)
htwos_link_platform_libs(data_service_cpp)