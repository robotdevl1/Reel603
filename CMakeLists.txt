cmake_minimum_required(VERSION 3.20)
project(SegaBassNative CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g")

include(FetchContent)
option(BASS_FETCH_SDL "Fetch and build SDL3 (static) instead of the system's" OFF)

# ---- Vulkan: system headers when present, else Khronos' headers (Apache-2.0)
find_path(VULKAN_HEADER_DIR vulkan/vulkan.h)
if(NOT VULKAN_HEADER_DIR)
  FetchContent_Declare(vulkan_headers
    URL https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.3.296.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(vulkan_headers)
  set(VULKAN_HEADER_DIR ${vulkan_headers_SOURCE_DIR}/include)
endif()
find_library(VULKAN_LIB NAMES vulkan libvulkan.so.1 REQUIRED)

# ---- SDL3
if(BASS_FETCH_SDL)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(sdl3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.2.26/SDL3-3.2.26.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(sdl3)
  set(SDL_TARGET SDL3::SDL3-static)
else()
  find_package(SDL3 REQUIRED CONFIG)
  set(SDL_TARGET SDL3::SDL3)
endif()

# ---- shaders: GLSL -> SPIR-V as C arrays (glslc -mfmt=num)
find_program(GLSLC glslc REQUIRED)
set(SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_DIR})
set(SHADER_INCS)
foreach(s model.vert model.frag layer.vert layer.frag)
  set(src ${CMAKE_SOURCE_DIR}/src/video/shaders/${s})
  set(out ${SHADER_DIR}/${s}.inc)
  add_custom_command(OUTPUT ${out}
    COMMAND ${GLSLC} -O --target-env=vulkan1.3 -mfmt=num -o ${out} ${src}
    DEPENDS ${src} COMMENT "glslc ${s}")
  list(APPEND SHADER_INCS ${out})
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_INCS})

add_library(bass_core STATIC
  src/cpu/ppc.cpp
  src/board/model3.cpp
  src/board/real3d.cpp
  src/video/tilegen.cpp
  src/video/scene.cpp
  src/video/vk_renderer.cpp
)
add_dependencies(bass_core shaders)
target_include_directories(bass_core PUBLIC ${VULKAN_HEADER_DIR} ${SHADER_DIR})
target_link_libraries(bass_core PUBLIC ${VULKAN_LIB})
target_compile_options(bass_core PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

add_executable(bass_headless src/tools/headless.cpp)
target_link_libraries(bass_headless bass_core)

add_executable(SegaBass src/main.cpp)
target_link_libraries(SegaBass bass_core ${SDL_TARGET})
if(BASS_FETCH_SDL)
  # the portable build carries its C++ runtime
  target_link_options(SegaBass PRIVATE -static-libstdc++ -static-libgcc)
endif()
