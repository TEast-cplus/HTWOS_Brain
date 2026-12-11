cmake_minimum_required(VERSION 3.20)

# HTWOS Contract — Protobuf（+ 可选 gRPC）代码生成
option(HTWOS_CONTRACT_GRPC "Generate gRPC C++ stubs for Robot OS V1.0 contracts" OFF)

set(HTWOS_PROTO_IMPORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/proto")
file(GLOB_RECURSE _HTWOS_PROTO_PRECHECK CONFIGURE_DEPENDS
     "${HTWOS_PROTO_IMPORT_DIR}/htwos/**/*.proto")
list(LENGTH _HTWOS_PROTO_PRECHECK _HTWOS_PROTO_COUNT)
if(_HTWOS_PROTO_COUNT LESS 10)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  execute_process(
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/architecture/sync_contract_proto.py"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."
    RESULT_VARIABLE _HTWOS_SYNC_RC
    OUTPUT_VARIABLE _HTWOS_SYNC_OUT
    ERROR_VARIABLE _HTWOS_SYNC_ERR
  )
  if(NOT _HTWOS_SYNC_RC EQUAL 0)
    message(FATAL_ERROR "sync_contract_proto.py failed: ${_HTWOS_SYNC_OUT}\n${_HTWOS_SYNC_ERR}")
  endif()
  message(STATUS "${_HTWOS_SYNC_OUT}")
endif()
set(HTWOS_PROTO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")

file(GLOB_RECURSE HTWOS_PROTO_FILES CONFIGURE_DEPENDS
     "${HTWOS_PROTO_IMPORT_DIR}/htwos/**/*.proto")

if(HTWOS_PROTO_FILES STREQUAL "")
  message(FATAL_ERROR
    "No .proto under interfaces/proto/htwos. Run: python scripts/architecture/sync_contract_proto.py")
endif()

find_package(Protobuf REQUIRED)

foreach(_proto_abs IN LISTS HTWOS_PROTO_FILES)
  file(RELATIVE_PATH _proto_rel "${HTWOS_PROTO_IMPORT_DIR}" "${_proto_abs}")
  get_filename_component(_proto_dir "${_proto_rel}" DIRECTORY)
  get_filename_component(_proto_name "${_proto_rel}" NAME_WE)
  set(_gen_cc "${HTWOS_PROTO_GEN_DIR}/${_proto_dir}/${_proto_name}.pb.cc")
  set(_gen_h "${HTWOS_PROTO_GEN_DIR}/${_proto_dir}/${_proto_name}.pb.h")
  list(APPEND HTWOS_PROTO_GEN_SRCS "${_gen_cc}")
  list(APPEND HTWOS_PROTO_GEN_HDRS "${_gen_h}")
  set(_protoc_include_args -I "${HTWOS_PROTO_IMPORT_DIR}")
  if(Protobuf_INCLUDE_DIRS)
    foreach(_inc IN LISTS Protobuf_INCLUDE_DIRS)
      list(APPEND _protoc_include_args -I "${_inc}")
    endforeach()
  endif()
  add_custom_command(
    OUTPUT "${_gen_cc}" "${_gen_h}"
    COMMAND protobuf::protoc
      --cpp_out=${HTWOS_PROTO_GEN_DIR}
      ${_protoc_include_args}
      "${_proto_abs}"
    DEPENDS "${_proto_abs}"
    COMMENT "protoc ${_proto_rel}"
    VERBATIM
  )
endforeach()

add_library(htwos_contract_proto STATIC ${HTWOS_PROTO_GEN_SRCS} ${HTWOS_PROTO_GEN_HDRS})
add_library(htwos::contract_proto ALIAS htwos_contract_proto)
target_include_directories(htwos_contract_proto
  PUBLIC
    "${HTWOS_PROTO_GEN_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cpp/include"
    "$<TARGET_PROPERTY:protobuf::libprotobuf,INTERFACE_INCLUDE_DIRECTORIES>"
)
target_link_libraries(htwos_contract_proto PUBLIC protobuf::libprotobuf)
target_compile_features(htwos_contract_proto PUBLIC cxx_std_20)

if(HTWOS_CONTRACT_GRPC)
  find_package(gRPC CONFIG QUIET)
  if(NOT gRPC_FOUND)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(GRPCPP grpc++ IMPORTED_TARGET)
    endif()
  endif()
  if(gRPC_FOUND OR GRPCPP_FOUND)
    foreach(_proto_abs IN LISTS HTWOS_PROTO_FILES)
      file(RELATIVE_PATH _proto_rel "${HTWOS_PROTO_IMPORT_DIR}" "${_proto_abs}")
      get_filename_component(_proto_dir "${_proto_rel}" DIRECTORY)
      get_filename_component(_proto_name "${_proto_rel}" NAME_WE)
      set(_grpc_cc "${HTWOS_PROTO_GEN_DIR}/${_proto_dir}/${_proto_name}.grpc.pb.cc")
      set(_grpc_h "${HTWOS_PROTO_GEN_DIR}/${_proto_dir}/${_proto_name}.grpc.pb.h")
      list(APPEND HTWOS_GRPC_GEN_SRCS "${_grpc_cc}")
      list(APPEND HTWOS_GRPC_GEN_HDRS "${_grpc_h}")
      add_custom_command(
        OUTPUT "${_grpc_cc}" "${_grpc_h}"
        COMMAND protobuf::protoc
          --grpc_out=${HTWOS_PROTO_GEN_DIR}
          --plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>
          -I "${HTWOS_PROTO_IMPORT_DIR}"
          -I "${Protobuf_INCLUDE_DIRS}"
          "${_proto_abs}"
        DEPENDS "${_proto_abs}"
        COMMENT "protoc grpc ${_proto_rel}"
        VERBATIM
      )
    endforeach()
    add_library(htwos_contract_grpc STATIC ${HTWOS_GRPC_GEN_SRCS} ${HTWOS_GRPC_GEN_HDRS})
    add_library(htwos::contract_grpc ALIAS htwos_contract_grpc)
    target_link_libraries(htwos_contract_grpc PUBLIC htwos_contract_proto gRPC::grpc++)
    target_compile_features(htwos_contract_grpc PUBLIC cxx_std_20)
  else()
    message(WARNING "HTWOS_CONTRACT_GRPC=ON but gRPC not found; skipping grpc stubs")
  endif()
endif()