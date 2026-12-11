cmake_minimum_required(VERSION 3.20)
project(htwos_platform_service VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()
htwos_option_service_build_tests(PLATFORM_BUILD_TESTS)
if(PLATFORM_BUILD_TESTS)
  htwos_deps_googletest()
endif()

add_library(platform_core src/process_registry.cpp src/health_aggregator.cpp)
target_include_directories(platform_core PUBLIC include)
target_link_libraries(platform_core PUBLIC nlohmann_json::nlohmann_json)
target_include_directories(platform_core PRIVATE ${httplib_SOURCE_DIR})

set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
add_executable(platform_service_cpp src/main.cpp src/http_server.cpp)
target_link_libraries(platform_service_cpp PRIVATE platform_core)
target_include_directories(platform_service_cpp PRIVATE
  ${httplib_SOURCE_DIR} ${HTWOS_COMMON_INCLUDE})
htwos_link_platform_libs(platform_service_cpp)

if(PLATFORM_BUILD_TESTS)
  enable_testing()
  add_executable(platform_service_tests tests/test_registry.cpp)
  target_link_libraries(platform_service_tests PRIVATE platform_core
                        GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(platform_service_tests)
endif()