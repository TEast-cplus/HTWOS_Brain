set(HTWOS_RCU rdks600 CACHE STRING "" FORCE)
set(HTWOS_RCU_CXX_FLAGS "-march=armv8.2-a" CACHE STRING "" FORCE)
include(${CMAKE_CURRENT_LIST_DIR}/rcu-common.cmake)