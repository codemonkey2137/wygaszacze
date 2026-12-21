cmake_minimum_required(VERSION 3.24)
project(MateriumClock VERSION 1.0.2 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "MateriumClock.scr is a Win32 / Direct3D 11 target. Build on Windows.")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

file(GLOB FXC_CANDIDATES "$ENV{ProgramFiles(x86)}/Windows Kits/10/bin/*/x64/fxc.exe")
if(FXC_CANDIDATES)
  list(SORT FXC_CANDIDATES COMPARE NATURAL ORDER DESCENDING)
  list(GET FXC_CANDIDATES 0 FXC_EXECUTABLE)
else()
  find_program(FXC_EXECUTABLE NAMES fxc.exe fxc)
endif()
if(NOT FXC_EXECUTABLE)
  message(FATAL_ERROR "fxc.exe not found. Install the Windows 10/11 SDK with the Desktop C++ workload.")
endif()
message(STATUS "Using fxc: ${FXC_EXECUTABLE}")

set(GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(SHADER_BIN_DIR "${GENERATED_DIR}/shaders")
set(SIM_HLSL "${CMAKE_SOURCE_DIR}/shaders/sim.hlsl")
set(RENDER_HLSL "${CMAKE_SOURCE_DIR}/shaders/render.hlsl")
set(INIT_CSO "${SHADER_BIN_DIR}/init.cso")
set(VS_CSO "${SHADER_BIN_DIR}/vs.cso")
set(PS_CSO "${SHADER_BIN_DIR}/ps.cso")

add_custom_command(
  OUTPUT "${INIT_CSO}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_BIN_DIR}"
  COMMAND "${FXC_EXECUTABLE}" /nologo /O1 /T cs_5_0 /E InitCS /Fo "${INIT_CSO}" "${SIM_HLSL}"
  DEPENDS "${SIM_HLSL}"
  VERBATIM
)
add_custom_command(
  OUTPUT "${VS_CSO}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_BIN_DIR}"
  COMMAND "${FXC_EXECUTABLE}" /nologo /O1 /T vs_5_0 /E VSMain /Fo "${VS_CSO}" "${RENDER_HLSL}"
  DEPENDS "${RENDER_HLSL}"
  VERBATIM
)
add_custom_command(
  OUTPUT "${PS_CSO}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_BIN_DIR}"
  COMMAND "${FXC_EXECUTABLE}" /nologo /O1 /T ps_5_0 /E PSMain /Fo "${PS_CSO}" "${RENDER_HLSL}"
  DEPENDS "${RENDER_HLSL}"
  VERBATIM
)

set(SIM_CSOS)
foreach(MODE RANGE 0 11)
  set(CSO "${SHADER_BIN_DIR}/sim_${MODE}.cso")
  list(APPEND SIM_CSOS "${CSO}")
  add_custom_command(
    OUTPUT "${CSO}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_BIN_DIR}"
    COMMAND "${FXC_EXECUTABLE}" /nologo /O1 /T cs_5_0 /E SimCS /D "MATERIAL_MODE=${MODE}" /Fo "${CSO}" "${SIM_HLSL}"
    DEPENDS "${SIM_HLSL}"
    VERBATIM
  )
endforeach()

set(GENERATED_SHADERS "${GENERATED_DIR}/generated_shaders.h")
add_custom_command(
  OUTPUT "${GENERATED_SHADERS}"
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/embed_shaders.py"
          --init "${INIT_CSO}"
          --sims ${SIM_CSOS}
          --vs "${VS_CSO}"
          --ps "${PS_CSO}"
          --out "${GENERATED_SHADERS}"
  DEPENDS
    "${CMAKE_SOURCE_DIR}/scripts/embed_shaders.py"
    "${INIT_CSO}" ${SIM_CSOS} "${VS_CSO}" "${PS_CSO}"
  VERBATIM
)
set_source_files_properties("${GENERATED_SHADERS}" PROPERTIES GENERATED TRUE)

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
target_link_libraries(MateriumClock PRIVATE d3d11 dxgi user32 gdi32 advapi32 shell32)
set_target_properties(MateriumClock PROPERTIES OUTPUT_NAME "MateriumClock")
