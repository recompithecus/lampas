cmake_minimum_required(VERSION 3.20)
project(aladdin C)
add_subdirectory(${NSHVC_ROOT} nshvc)
include(${NSHVC_ROOT}/cmake/NshvcGame.cmake)
file(GLOB_RECURSE game_sources CONFIGURE_DEPENDS src/*.c)
nshvc_game(aladdin SOURCES ${game_sources} ASSETS assets ICON icon/icon.png TITLE "Aladdin")
target_include_directories(aladdin PRIVATE src)
target_compile_options(aladdin PRIVATE -std=gnu11 -Wall -Wextra)
# Save-file mtimes: 6.17 has no public metadata query. Ask the same host for
# the folder that nshvc_save_read uses rather than duplicating its path rules.
target_include_directories(aladdin PRIVATE ${NSHVC_ROOT}/src/host)
