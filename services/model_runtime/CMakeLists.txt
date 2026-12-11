cmake_minimum_required(VERSION 3.20)
project(htwos_model_runtime VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
set(HTWOS_MODEL_RUNTIME_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../HTWOS/modules/model_runtime")
htwos_deps_json_httplib()
if(EXISTS "${HTWOS_MODEL_RUNTIME_DIR}/CMakeLists.txt")
  set(HTWOS_MODEL_RUNTIME_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  add_subdirectory("${HTWOS_MODEL_RUNTIME_DIR}" _deps_htwos_model_runtime)
endif()
htwos_option_service_build_tests(MODEL_RUNTIME_BUILD_TESTS)
if(MODEL_RUNTIME_BUILD_TESTS)
  htwos_deps_googletest()
endif()

add_library(model_core
  src/types.cpp
  src/model_contract.cpp
  src/action_output_guard.cpp
  src/native_provider.cpp
  src/inference_scheduler.cpp
  src/ai_router.cpp
  src/registry.cpp
  src/inference_runtime.cpp
  src/model_manager.cpp
  src/intent_inferencer.cpp
  src/intent_json_parser.cpp
)
target_include_directories(model_core PUBLIC include)
target_link_libraries(model_core PUBLIC nlohmann_json::nlohmann_json)
if(TARGET htwos_model_runtime)
  target_link_libraries(model_core PUBLIC htwos_model_runtime)
  target_compile_definitions(model_core PUBLIC HTWOS_MODEL_RUNTIME_MODULE=1)
endif()
# P05 实验室 HTTP 意图代理始终走 brain 侧配置与 httplib 客户端
target_sources(model_core PRIVATE src/platform_config.cpp src/http_llm_client.cpp)
htwos_target_common_includes(model_core)
target_include_directories(model_core PRIVATE ${httplib_SOURCE_DIR})

add_executable(model_runtime_cpp src/main.cpp src/http_server.cpp)
target_link_libraries(model_runtime_cpp PRIVATE model_core)
target_include_directories(model_runtime_cpp PRIVATE ${httplib_SOURCE_DIR})
htwos_target_common_includes(model_runtime_cpp)
htwos_link_platform_libs(model_runtime_cpp)

if(MODEL_RUNTIME_BUILD_TESTS)
  enable_testing()
  add_executable(model_runtime_tests tests/test_registry.cpp)
  target_link_libraries(model_runtime_tests PRIVATE model_core GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(model_runtime_tests)
endif()