cmake_minimum_required(VERSION 3.20)
project(htwos_intelligence_service VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/cmake/HtwosFetchDeps.cmake)
htwos_deps_json_httplib()

add_executable(
  intelligence_service_cpp
  src/main.cpp
  src/types.cpp
  src/context_manager.cpp
  src/memory_manager.cpp
  src/model_client.cpp
  src/skill_validator.cpp
  src/plan_builder.cpp
  src/agent_runtime.cpp
)
set(HTWOS_COMMON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../../interfaces/cpp/include)
target_include_directories(intelligence_service_cpp PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${httplib_SOURCE_DIR}
  ${HTWOS_COMMON_INCLUDE}
)
target_link_libraries(intelligence_service_cpp PRIVATE nlohmann_json::nlohmann_json)
htwos_link_platform_libs(intelligence_service_cpp)