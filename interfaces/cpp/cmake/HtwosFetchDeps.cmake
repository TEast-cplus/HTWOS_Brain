# Offline-friendly json / httplib / googletest for HTWOS C++ services.
cmake_minimum_required(VERSION 3.20)

option(HTWOS_PREFER_VENDOR_DEPS
  "Use services/capability_service_cpp/vendor for json+httplib when present"
  ON)

get_filename_component(HTWOS_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(HTWOS_VENDOR_DIR "${HTWOS_REPO_ROOT}/services/capability_service_cpp/vendor" CACHE INTERNAL "")
set(HTWOS_COMMON_INCLUDE "${HTWOS_REPO_ROOT}/interfaces/cpp/include" CACHE INTERNAL "")

function(htwos_target_common_includes target)
  target_include_directories(${target} PRIVATE "${HTWOS_COMMON_INCLUDE}")
endfunction()

function(_htwos_git_repo repo_suffix out_var)
  if(DEFINED ENV{HTWOS_GITHUB_MIRROR} AND NOT "$ENV{HTWOS_GITHUB_MIRROR}" STREQUAL "")
    string(REGEX REPLACE "/$" "" _mirror "$ENV{HTWOS_GITHUB_MIRROR}")
    set(${out_var} "${_mirror}/${repo_suffix}" PARENT_SCOPE)
  else()
    set(${out_var} "https://github.com/${repo_suffix}" PARENT_SCOPE)
  endif()
endfunction()

function(htwos_has_vendor_googletest out_var)
  if(EXISTS "${HTWOS_VENDOR_DIR}/googletest/CMakeLists.txt")
    set(${out_var} TRUE PARENT_SCOPE)
  else()
    set(${out_var} FALSE PARENT_SCOPE)
  endif()
endfunction()

# Default unit tests OFF when using vendor tree but googletest is not vendored (no GitHub).
function(htwos_option_service_build_tests option_name)
  htwos_has_vendor_googletest(_has_gtest)
  if(HTWOS_PREFER_VENDOR_DEPS AND NOT _has_gtest)
    set(_default OFF)
  else()
    set(_default ON)
  endif()
  if(NOT DEFINED ${option_name})
    option(${option_name} "Build unit tests for this service" ${_default})
  endif()
endfunction()

function(htwos_deps_json_httplib)
  set(JSON_BuildTests OFF CACHE INTERNAL "")

  if(HTWOS_PREFER_VENDOR_DEPS AND EXISTS "${HTWOS_VENDOR_DIR}/json/CMakeLists.txt")
    message(STATUS "HTWOS FetchDeps: vendor json+httplib (${HTWOS_VENDOR_DIR})")
    if(NOT TARGET nlohmann_json::nlohmann_json)
      add_subdirectory("${HTWOS_VENDOR_DIR}/json" "${CMAKE_BINARY_DIR}/_htwos_deps/json"
        EXCLUDE_FROM_ALL)
    endif()
    set(httplib_SOURCE_DIR "${HTWOS_VENDOR_DIR}/httplib" PARENT_SCOPE)
    return()
  endif()

  include(FetchContent)
  _htwos_git_repo("nlohmann/json.git" _json_repo)
  _htwos_git_repo("yhirose/cpp-httplib.git" _httplib_repo)
  message(STATUS "HTWOS FetchDeps: FetchContent json (${_json_repo})")
  FetchContent_Declare(json GIT_REPOSITORY "${_json_repo}" GIT_TAG v3.11.3 GIT_SHALLOW TRUE)
  FetchContent_Declare(httplib GIT_REPOSITORY "${_httplib_repo}" GIT_TAG v0.18.3 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(json httplib)
endfunction()

function(htwos_link_platform_libs target)
  if(WIN32)
    target_link_libraries(${target} PRIVATE ws2_32)
  elseif(UNIX AND NOT APPLE)
    find_package(Threads REQUIRED)
    target_link_libraries(${target} PRIVATE Threads::Threads)
  endif()
endfunction()

function(htwos_deps_googletest)
  if(EXISTS "${HTWOS_VENDOR_DIR}/googletest/CMakeLists.txt")
    message(STATUS "HTWOS FetchDeps: vendor googletest")
    if(NOT TARGET gtest)
      add_subdirectory("${HTWOS_VENDOR_DIR}/googletest" "${CMAKE_BINARY_DIR}/_htwos_deps/googletest"
        EXCLUDE_FROM_ALL)
    endif()
    return()
  endif()

  include(FetchContent)
  _htwos_git_repo("google/googletest.git" _gtest_repo)
  message(STATUS "HTWOS FetchDeps: FetchContent googletest (${_gtest_repo})")
  FetchContent_Declare(googletest GIT_REPOSITORY "${_gtest_repo}" GIT_TAG v1.15.2 GIT_SHALLOW TRUE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
endfunction()