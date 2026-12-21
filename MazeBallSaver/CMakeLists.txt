cmake_minimum_required(VERSION 3.24)
project(MazeBallSaver VERSION 1.0.0 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "MazeBallSaver is a native Windows screensaver and must be built on Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(GENERATED_SHADER_HEADER "${GENERATED_DIR}/shaders.hpp")
add_custom_command(
  OUTPUT "${GENERATED_SHADER_HEADER}"
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/embed_shaders.py"
          --out "${GENERATED_SHADER_HEADER}"
          "${CMAKE_SOURCE_DIR}/shaders/scene.hlsl"
          "${CMAKE_SOURCE_DIR}/shaders/post.hlsl"
          "${CMAKE_SOURCE_DIR}/shaders/trail.hlsl"
  DEPENDS
          "${CMAKE_SOURCE_DIR}/scripts/embed_shaders.py"
          "${CMAKE_SOURCE_DIR}/shaders/scene.hlsl"
          "${CMAKE_SOURCE_DIR}/shaders/post.hlsl"
          "${CMAKE_SOURCE_DIR}/shaders/trail.hlsl"
  VERBATIM
)
add_custom_target(embed_shaders DEPENDS "${GENERATED_SHADER_HEADER}")

add_executable(MazeBallSaver WIN32
  src/main.cpp
  src/maze.cpp
  src/physics.cpp
  src/renderer.cpp
  src/audio.cpp
  src/math.hpp
  src/maze.hpp
  src/physics.hpp
  src/renderer.hpp
  src/audio.hpp
  "${GENERATED_SHADER_HEADER}"
)
add_dependencies(MazeBallSaver embed_shaders)
target_include_directories(MazeBallSaver PRIVATE src "${GENERATED_DIR}")
target_compile_definitions(MazeBallSaver PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
  target_compile_options(MazeBallSaver PRIVATE /W4 /permissive- /EHsc /utf-8)
  target_compile_definitions(MazeBallSaver PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_link_libraries(MazeBallSaver PRIVATE
  d3d11 dxgi d3dcompiler user32 gdi32 advapi32 shell32 comctl32 wtsapi32 powrprof winmm
)
set_target_properties(MazeBallSaver PROPERTIES OUTPUT_NAME "MazeBallSaver")
