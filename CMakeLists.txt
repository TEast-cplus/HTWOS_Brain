cmake_minimum_required(VERSION 3.20)
project(htwos_brain_superbuild VERSION 1.0.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/interfaces/cpp/cmake/HtwosUtf8.cmake)
htwos_enable_utf8_source_global()

option(HTWOS_BUILD_ALL_SERVICES "Build all C++ services" ON)
option(HTWOS_BUILD_CONTRACTS "Build interfaces/ protobuf contracts" ON)

if(HTWOS_BUILD_CONTRACTS)
  add_subdirectory(interfaces)
endif()

if(HTWOS_BUILD_ALL_SERVICES)
  add_subdirectory(services/gateway_service_cpp)
  add_subdirectory(services/platform_service_cpp)
  add_subdirectory(services/control_service_cpp)
  add_subdirectory(services/model_runtime_cpp)
  add_subdirectory(services/data_service_cpp)
  add_subdirectory(services/intelligence_service_cpp)
  add_subdirectory(services/communication_service_cpp)
  add_subdirectory(services/capability_service_cpp)
  add_subdirectory(services/task_service_cpp)
endif()