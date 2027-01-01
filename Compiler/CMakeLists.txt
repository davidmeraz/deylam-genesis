cmake_minimum_required(VERSION 3.24)
project(DeylamGenesis VERSION 0.84.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Fields left out of an initializer take their default value on purpose. GCC takes accessors that
# return a scene part or a constant list for dangling references. The sanitize preset covers them.
add_compile_options(-Wall -Wextra -Wno-missing-field-initializers)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-Wno-dangling-reference)
endif()
option(GENESIS_SANITIZE "Stop at the first memory error or undefined behavior" OFF)
if(GENESIS_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
cmake_path(GET CMAKE_CURRENT_SOURCE_DIR PARENT_PATH GENESIS_ROOT)
list(APPEND CMAKE_PREFIX_PATH "${GENESIS_ROOT}/build/sdk/usr")
find_package(Qt6 REQUIRED COMPONENTS Widgets Svg Network Concurrent)
find_package(Vulkan REQUIRED COMPONENTS glslc)
find_package(assimp CONFIG REQUIRED)
find_package(LibArchive REQUIRED)

set_source_files_properties(
    ../engine/project/io.cpp
    ../engine/animation/animationexport.cpp
    ../editor/main.cpp
    ../editor/studio/live.cpp
    ../editor/studio/studio.cpp
    ../editor/studio/studiolayout.cpp
    ../editor/studio/studiodocument.cpp
    ../editor/studio/studiocommands.cpp
    ../editor/studio/studiomenus.cpp
    ../editor/projects/projects.cpp
    ../editor/projects/hub.cpp
    ../mcp/session.cpp
    ../tests/integration/mcp.cpp
    ../tests/graphics/editor.cpp
    PROPERTIES COMPILE_DEFINITIONS "GENESIS_VERSION=\"${PROJECT_VERSION}\"")

include(CMake/Engine.cmake)
include(CMake/Mcp.cmake)
include(CMake/Editor.cmake)
include(CMake/Tests.cmake)
