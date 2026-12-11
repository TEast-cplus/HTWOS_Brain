cmake_minimum_required(VERSION 3.20)
project(htwos_skill_service CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()
htwos_option_service_build_tests(SKILL_BUILD_TESTS)
if(SKILL_BUILD_TESTS)
  htwos_deps_googletest()
endif()

add_library(skill_core
  src/auth.cpp
  src/registry.cpp
  src/runtime.cpp
  src/capability_client.cpp
  src/state_machine.cpp
  src/errors.cpp
)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../../interfaces/cpp/include)
target_include_directories(skill_core PUBLIC include ${HTWOS_COMMON_INCLUDE})
target_include_directories(skill_core PRIVATE ${httplib_SOURCE_DIR})
target_link_libraries(skill_core PUBLIC nlohmann_json::nlohmann_json)

add_executable(skill_service src/main.cpp src/http_server.cpp)
target_link_libraries(skill_service PRIVATE skill_core)
target_include_directories(skill_service PRIVATE ${httplib_SOURCE_DIR})

if(SKILL_BUILD_TESTS)
  enable_testing()
  add_executable(skill_service_tests
    tests/test_state_machine.cpp
    tests/test_registry.cpp
    tests/test_runtime.cpp
  )
  target_link_libraries(skill_service_tests PRIVATE skill_core GTest::gtest_main)
  target_include_directories(skill_service_tests PRIVATE include)
  include(GoogleTest)
  gtest_discover_tests(skill_service_tests)
endif()

if(WIN32)
  target_compile_definitions(skill_service PRIVATE _WIN32_WINNT=0x0A00)
endif()
htwos_link_platform_libs(skill_service)