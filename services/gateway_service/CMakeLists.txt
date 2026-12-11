cmake_minimum_required(VERSION 3.20)
project(htwos_gateway_service VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()
htwos_option_service_build_tests(GATEWAY_BUILD_TESTS)
if(GATEWAY_BUILD_TESTS)
  htwos_deps_googletest()
endif()

add_library(gateway_core src/types.cpp)
target_include_directories(gateway_core PUBLIC include)

add_executable(gateway_service_cpp src/main.cpp src/http_server.cpp
                                     src/task_proxy_client.cpp)
target_link_libraries(gateway_service_cpp PRIVATE gateway_core
                      nlohmann_json::nlohmann_json)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
target_include_directories(gateway_service_cpp PRIVATE ${httplib_SOURCE_DIR}
                           ${HTWOS_COMMON_INCLUDE})
htwos_link_platform_libs(gateway_service_cpp)

if(GATEWAY_BUILD_TESTS)
  enable_testing()
  add_executable(gateway_service_tests tests/test_http_api.cpp
                 tests/test_trace_log.cpp src/http_server.cpp)
  target_link_libraries(gateway_service_tests PRIVATE gateway_core
                        GTest::gtest_main nlohmann_json::nlohmann_json)
  target_include_directories(gateway_service_tests PRIVATE include
                               ${httplib_SOURCE_DIR} ${HTWOS_COMMON_INCLUDE})
  if(WIN32)
    target_link_libraries(gateway_service_tests PRIVATE ws2_32)
  endif()
  include(GoogleTest)
  gtest_discover_tests(gateway_service_tests)
endif()