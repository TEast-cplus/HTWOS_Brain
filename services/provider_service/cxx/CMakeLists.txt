cmake_minimum_required(VERSION 3.20)
project(htwos_provider_service CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()
htwos_option_service_build_tests(PROVIDER_BUILD_TESTS)
if(PROVIDER_BUILD_TESTS)
  htwos_deps_googletest()
endif()

add_library(provider_core
  src/types.cpp
  src/state_machine.cpp
  src/errors.cpp
  src/auth.cpp
  src/manager.cpp
  src/hbox_bridge.cpp
  src/model_reserve.cpp
  src/hal/device_manager.cpp
)
target_include_directories(provider_core PUBLIC include)
target_link_libraries(provider_core PUBLIC nlohmann_json::nlohmann_json)
htwos_target_common_includes(provider_core)
target_include_directories(provider_core PRIVATE ${httplib_SOURCE_DIR})

add_executable(provider_service src/main.cpp src/http_server.cpp)
target_link_libraries(provider_service PRIVATE provider_core)
target_include_directories(provider_service PRIVATE ${httplib_SOURCE_DIR})
htwos_target_common_includes(provider_service)

if(PROVIDER_BUILD_TESTS)
  enable_testing()
  add_executable(provider_service_tests
    tests/test_state_machine.cpp
    tests/test_manager.cpp
    tests/test_hal.cpp
    tests/test_http_api.cpp
    src/http_server.cpp
  )
  target_link_libraries(provider_service_tests PRIVATE provider_core GTest::gtest_main)
  target_include_directories(provider_service_tests PRIVATE include ${httplib_SOURCE_DIR})
  include(GoogleTest)
  gtest_discover_tests(provider_service_tests)
endif()

if(WIN32)
  target_compile_definitions(provider_service PRIVATE _WIN32_WINNT=0x0A00)
  target_link_libraries(provider_service_tests PRIVATE ws2_32)
endif()
htwos_link_platform_libs(provider_service)