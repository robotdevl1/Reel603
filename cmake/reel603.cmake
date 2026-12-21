# Reel603: Get Bass on core603 (docs/plans/CORE_SPLIT.md phase 3), built in
# its own build folder while the old program (the rest of CMakeLists.txt)
# still builds beside it:
#   cmake -S . -B build-core -G Ninja -DREEL_CORE=ON [-DCORE_DIR=../core603]
#   ninja -C build-core reel603_headless
# Included by CMakeLists.txt, which stops after it.

# a*b+c never fused into one rounding: the interpreter and the translated
# code (MIR, which does not fuse) must give the same results on any CPU
add_compile_options(-ffp-contract=off)

# ---- the core (core603: its own repository, a submodule at core/).
# -DCORE_DIR=../core603 builds against a working checkout while changing both.
set(CORE_DIR ${CMAKE_SOURCE_DIR}/core CACHE PATH "core603's folder (default: the submodule core/)")
if(NOT EXISTS ${CORE_DIR}/CMakeLists.txt)
  message(FATAL_ERROR "core603 not found at ${CORE_DIR}: git submodule update --init")
endif()
enable_testing()   # before the core: its core603_tests is run by ctest here too
add_subdirectory(${CORE_DIR} core603)

# ---- MAME's ROM set table (tools/romsets.json, BSD-3 data) built into the program
set(ROMSETS_C ${CMAKE_BINARY_DIR}/romsets_json.c)
add_custom_command(OUTPUT ${ROMSETS_C}
  COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_SOURCE_DIR}/tools/romsets.json -DOUT=${ROMSETS_C} -DNAME=romsets_json -P ${CORE_DIR}/tools/embed.cmake
  DEPENDS ${CMAKE_SOURCE_DIR}/tools/romsets.json ${CORE_DIR}/tools/embed.cmake COMMENT "embedding romsets.json")

# ---- the program's version (core tools/version.cmake; src/reel/version.h)
set(REEL603_VERSION "" CACHE STRING "the program's version (empty: REEL603_VERSION from the environment, else git describe)")
set(VERSION_CPP ${CMAKE_BINARY_DIR}/version.cpp)
add_custom_target(version_cpp
  COMMAND ${CMAKE_COMMAND} -DOUT=${VERSION_CPP} -DSRC=${CMAKE_SOURCE_DIR} -DVERSION=${REEL603_VERSION} -DVERSION_ENV=REEL603_VERSION -DVERSION_FUNC=reel603_version -P ${CORE_DIR}/tools/version.cmake
  BYPRODUCTS ${VERSION_CPP} COMMENT "the program's version")

# ---- Get Bass's part (src/reel/)
add_library(reel603_game STATIC
  src/reel/reel_module.cpp
  src/reel/reel_headless.cpp
  src/reel/reel_cabinet.cpp
  src/reel/reel_settings.cpp
  src/reel/reel_rows.cpp
  src/reel/reel_look.cpp
  ${ROMSETS_C}
  ${VERSION_CPP})
add_dependencies(reel603_game version_cpp shaders)
target_link_libraries(reel603_game PUBLIC core603_ui)
target_include_directories(reel603_game PUBLIC ${CMAKE_SOURCE_DIR}/src ${CORE_DIR}/src)
target_include_directories(reel603_game PRIVATE ${CMAKE_SOURCE_DIR}/src/reel)   # version.cpp: "version.h"
target_compile_options(reel603_game PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

add_executable(reel603_headless src/reel_headless_main.cpp)
target_link_libraries(reel603_headless core603_headless reel603_game)

# ---- the window: core603_app (app::run, SDL) around reel::Module
#   ninja -C build-core reel603
if(NOT D2_HEADLESS_ONLY)
  add_executable(reel603 src/reel_main.cpp)
  target_link_libraries(reel603 core603_app reel603_game)   # SDL through core603_app
  target_compile_options(reel603 PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()
