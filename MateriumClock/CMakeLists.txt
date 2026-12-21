cmake_minimum_required(VERSION 3.24)
project(MateriumClock VERSION 1.0.0 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "MateriumClock.scr is a Win32 / Direct3D 11 target. Build on Windows.")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(GENERATED_SHADERS "${GENERATED_DIR}/generated_shaders.h")
add_custom_command(
  OUTPUT "${GENERATED_SHADERS}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${GENERATED_DIR}"
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/embed_shaders.py"
          --sim "${CMAKE_SOURCE_DIR}/shaders/sim.hlsl"
          --render "${CMAKE_SOURCE_DIR}/shaders/render.hlsl"
          --out "${GENERATED_SHADERS}"
  DEPENDS
    "${CMAKE_SOURCE_DIR}/scripts/embed_shaders.py"
    "${CMAKE_SOURCE_DIR}/shaders/sim.hlsl"
    "${CMAKE_SOURCE_DIR}/shaders/render.hlsl"
  VERBATIM
)

add_executable(MateriumClock WIN32
  src/main.cpp
  "${GENERATED_SHADERS}"
)

target_compile_features(MateriumClock PRIVATE cxx_std_20)
target_include_directories(MateriumClock PRIVATE "${GENERATED_DIR}")
target_compile_definitions(MateriumClock PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
  target_compile_options(MateriumClock PRIVATE /W4 /permissive- /EHsc /utf-8)
  target_compile_definitions(MateriumClock PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_link_libraries(MateriumClock PRIVATE d3d11 dxgi d3dcompiler user32 gdi32 advapi32 shell32)
set_target_properties(MateriumClock PROPERTIES OUTPUT_NAME "MateriumClock")
