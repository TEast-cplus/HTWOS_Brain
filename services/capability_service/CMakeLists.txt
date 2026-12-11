cmake_minimum_required(VERSION 3.20)
project(capability_service_cpp VERSION 0.2.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CAPABILITY_USE_VENDOR "Prefer vendor/ tree when present" ON)

set(JSON_INCLUDE_DIR "")
set(HTTPLIB_INCLUDE_DIR "")
set(DOCTEST_INCLUDE_DIR "")

if(CAPABILITY_USE_VENDOR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/json/include")
  set(JSON_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/json/include")
  set(HTTPLIB_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/httplib")
  set(DOCTEST_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/doctest")
else()
  include(FetchContent)
  FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
  )
  FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.18.3
    GIT_SHALLOW TRUE
  )
  FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.11
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(json httplib doctest)
  set(JSON_INCLUDE_DIR "${json_SOURCE_DIR}/include")
  set(HTTPLIB_INCLUDE_DIR "${httplib_SOURCE_DIR}")
  set(DOCTEST_INCLUDE_DIR "${doctest_SOURCE_DIR}")
endif()

add_library(httplib_ext INTERFACE)
target_include_directories(httplib_ext INTERFACE "${HTTPLIB_INCLUDE_DIR}")

add_library(capability_core
  src/store.cpp
  src/seed_data.cpp
  src/json_codec.cpp
  src/util.cpp
  src/errors.cpp
  src/router.cpp
  src/provider_bridge.cpp
)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
target_include_directories(capability_core PUBLIC include "${JSON_INCLUDE_DIR}"
  ${HTWOS_COMMON_INCLUDE})
target_link_libraries(capability_core PUBLIC httplib_ext)

add_executable(capability_service_cpp src/main.cpp src/http_server.cpp)
target_link_libraries(capability_service_cpp PRIVATE capability_core httplib_ext)
target_include_directories(capability_service_cpp PRIVATE ${HTWOS_COMMON_INCLUDE})
htwos_link_platform_libs(capability_service_cpp)

if(CAPABILITY_USE_VENDOR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/json/include")
  set(_cap_tests_default OFF)
else()
  set(_cap_tests_default ON)
endif()
option(CAPABILITY_BUILD_TESTS "Build capability_service_cpp tests" ${_cap_tests_default})
if(CAPABILITY_BUILD_TESTS)
  enable_testing()
  add_executable(capability_service_tests
    tests/test_store.cpp
    tests/test_http_api.cpp
    tests/test_contract.cpp
    src/http_server.cpp
  )
  target_include_directories(capability_service_tests PRIVATE "${DOCTEST_INCLUDE_DIR}")
  target_link_libraries(capability_service_tests PRIVATE capability_core httplib_ext)
  if(WIN32)
    target_link_libraries(capability_service_tests PRIVATE ws2_32)
  endif()
  add_test(NAME capability_service_tests COMMAND capability_service_tests)
endif()