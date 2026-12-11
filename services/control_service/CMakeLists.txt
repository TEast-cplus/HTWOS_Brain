cmake_minimum_required(VERSION 3.20)
project(htwos_control_service VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()
htwos_option_service_build_tests(CONTROL_BUILD_TESTS)
if(CONTROL_BUILD_TESTS)
  htwos_deps_googletest()
endif()

add_library(control_core src/safety_guard.cpp src/action_pipeline.cpp
                      src/action_arbitration.cpp)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
target_include_directories(control_core PUBLIC include ${HTWOS_COMMON_INCLUDE})
target_link_libraries(control_core PUBLIC nlohmann_json::nlohmann_json)

add_executable(control_service_cpp src/main.cpp src/http_server.cpp)
target_link_libraries(control_service_cpp PRIVATE control_core)
target_include_directories(control_service_cpp PRIVATE ${httplib_SOURCE_DIR})
htwos_link_platform_libs(control_service_cpp)

if(CONTROL_BUILD_TESTS)
  enable_testing()
  add_executable(control_service_tests tests/test_safety_guard.cpp
                                        tests/test_action_arbitration.cpp)
  target_link_libraries(control_service_tests PRIVATE control_core
                        GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(control_service_tests)
endif()