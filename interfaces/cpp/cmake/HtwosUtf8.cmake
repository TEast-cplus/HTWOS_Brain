# HTWOS: UTF-8 源文件与字符串字面量（链路日志等中文输出）
# 在 project() 之后 include 并调用 htwos_enable_utf8_source_global()

function(htwos_enable_utf8_source_global)
  if(MSVC)
    add_compile_options(/utf-8)
  elseif(WIN32)
  # MinGW / llvm-mingw：显式 UTF-8，避免与控制台代码页混淆
    add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8)
  endif()
endfunction()

function(htwos_enable_utf8_source target)
  if(NOT TARGET ${target})
    return()
  endif()
  if(MSVC)
    target_compile_options(${target} PRIVATE /utf-8)
  elseif(WIN32)
    target_compile_options(${target} PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)
  endif()
endfunction()