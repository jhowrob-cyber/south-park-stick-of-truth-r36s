# stickoftruth - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(stickoftruth LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.16.1 REQUIRED CONFIG)
endif ()
rexglue_project(stickoftruth OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(STICKOFTRUTH_HOST_SOURCES src/stickoftruth_hooks.cpp src/r36s_tarefas.cpp src/r36s_camera.cpp
  src/r36s_malha.cpp
    src/r36s_anim.cpp src/r36s_ritmo.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(stickoftruth_common OBJECT ${STICKOFTRUTH_HOST_SOURCES})
rexglue_setup_host_library(stickoftruth_common)

if (WIN32)
  add_executable(stickoftruth WIN32 src/main.cpp)
else ()
  add_executable(stickoftruth src/main.cpp)
endif ()

rexglue_setup_target(stickoftruth)
target_link_libraries(stickoftruth PRIVATE stickoftruth_common)
