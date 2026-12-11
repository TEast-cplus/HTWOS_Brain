cmake_minimum_required(VERSION 3.20)
project(htwos_context_service VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()

add_executable(context_service_cpp src/main.cpp)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
target_include_directories(context_service_cpp PRIVATE
  ${httplib_SOURCE_DIR} ${HTWOS_COMMON_INCLUDE})
target_link_libraries(context_service_cpp PRIVATE nlohmann_json::nlohmann_json)
htwos_link_platform_libs(context_service_cpp)