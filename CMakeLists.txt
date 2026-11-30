cmake_minimum_required(VERSION 3.20)
project(SegaBassNative CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g")

add_library(bass_core STATIC
  src/cpu/ppc.cpp
  src/board/model3.cpp
  src/board/real3d.cpp
  src/video/tilegen.cpp
)
target_compile_options(bass_core PRIVATE -Wall -Wextra)

add_executable(bass_headless src/tools/headless.cpp)
target_link_libraries(bass_headless bass_core)
