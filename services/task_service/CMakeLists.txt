cmake_minimum_required(VERSION 3.20)
project(htwos_task_service VERSION 0.1.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/std:c++20)
else()
  add_compile_options(-std=c++20)
endif()

add_library(task_core
  src/types.cpp
  src/task_store.cpp
  src/scheduler.cpp
  src/orchestrator.cpp
  src/events.cpp
  src/json_codec.cpp
)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
target_include_directories(task_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    ${HTWOS_COMMON_INCLUDE}
)

add_executable(task_service_cpp src/main.cpp src/http_api.cpp)
target_link_libraries(task_service_cpp PRIVATE task_core)
target_include_directories(task_service_cpp PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

if(WIN32)
  if(MSVC)
    target_link_libraries(task_service_cpp PRIVATE ws2_32)
  else()
    target_link_options(task_service_cpp PRIVATE -lws2_32)
  endif()
elseif(UNIX AND NOT APPLE)
  find_package(Threads REQUIRED)
  target_link_libraries(task_service_cpp PRIVATE Threads::Threads)
  target_link_libraries(task_core PRIVATE Threads::Threads)
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_option_service_build_tests(TASK_SERVICE_BUILD_TESTS)
if(TASK_SERVICE_BUILD_TESTS)
  htwos_deps_googletest()

  add_executable(task_service_tests
    tests/test_scheduler.cpp
    tests/test_http_api.cpp
  )
  target_link_libraries(task_service_tests PRIVATE task_core GTest::gtest_main)
  target_include_directories(task_service_tests PRIVATE third_party)
  if(WIN32)
    if(MSVC)
      target_link_libraries(task_service_tests PRIVATE ws2_32)
    else()
      target_link_options(task_service_tests PRIVATE -lws2_32)
    endif()
  endif()
  include(GoogleTest)
  gtest_discover_tests(task_service_tests)
endif()