# HTWOS RCU 公共 CMake 片段（由 rcu-*.cmake 引入）
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED HTWOS_RCU)
  set(HTWOS_RCU "rk3588" CACHE STRING "RCU profile: rk3588 | rdks100 | rdks600")
endif()

if(DEFINED HTWOS_RCU_CXX_FLAGS AND NOT HTWOS_RCU_CXX_FLAGS STREQUAL "")
  add_compile_options(${HTWOS_RCU_CXX_FLAGS})
endif()

# 交付到 RCU 时建议 strip
option(HTWOS_STRIP_INSTALL "Strip binaries on install component" OFF)

message(STATUS "HTWOS RCU profile: ${HTWOS_RCU}")