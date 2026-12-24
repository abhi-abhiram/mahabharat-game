cmake_minimum_required(VERSION 3.28)
project(mahabharat LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(BIN_DIR ${CMAKE_BINARY_DIR}/bin)

include(cmake/deps.cmake)
include(cmake/shaders.cmake)

add_shader(bloom)
add_shader(mesh)
add_shader(shadow)
add_shader(sky)
add_shader(tonemap)

if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/models/arcane_elephant/arcane_elephant.glb)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/fetch_assets.py COMMAND_ERROR_IS_FATAL ANY)
endif()
file(MAKE_DIRECTORY ${BIN_DIR})
file(CREATE_LINK ${CMAKE_SOURCE_DIR}/assets ${BIN_DIR}/assets SYMBOLIC)

add_executable(game
  kit/assets/assets.cpp
  kit/gpu/gpu.cpp
  kit/knobs/knobs.cpp
  src/main.cpp
  src/app.cpp
  src/camera.cpp
  src/input.cpp
  src/look.cpp
  src/panel.cpp
  src/renderer.cpp
  src/scene.cpp
  src/shadow.cpp
  src/state.cpp
  src/ui.cpp
)
target_include_directories(game PRIVATE src .)
target_link_libraries(game PRIVATE SDL3::SDL3 glm::glm imgui fastgltf::fastgltf stb)
target_compile_definitions(game PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)
# Designated initializers leave defaulted fields out on purpose.
target_compile_options(game PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
set_target_properties(game PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${BIN_DIR} COMPILE_WARNING_AS_ERROR ON)
add_dependencies(game shaders)

# Tests, built and run by ./check. The example of each kit module is its test.
function(add_check name)
  add_executable(${name} EXCLUDE_FROM_ALL ${ARGN})
  target_include_directories(${name} PRIVATE src .)
  target_link_libraries(${name} PRIVATE glm::glm imgui)
  target_compile_definitions(${name} PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers -fsanitize=address,undefined)
  target_link_options(${name} PRIVATE -fsanitize=address,undefined)
  set_target_properties(${name} PROPERTIES COMPILE_WARNING_AS_ERROR ON RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)
  add_dependencies(tests ${name})
endfunction()

add_custom_target(tests)
add_check(kit_assets kit/assets/example.cpp kit/assets/assets.cpp)
target_link_libraries(kit_assets PRIVATE fastgltf::fastgltf stb)
add_check(kit_gpu kit/gpu/example.cpp kit/gpu/gpu.cpp)
target_link_libraries(kit_gpu PRIVATE SDL3::SDL3)
compile_shader(kit/gpu/example.slang ${CMAKE_BINARY_DIR}/tests/shaders shader_kit_gpu)
add_dependencies(kit_gpu shader_kit_gpu)
add_check(kit_knobs kit/knobs/example.cpp kit/knobs/knobs.cpp)
add_check(panel tests/panel_test.cpp src/panel.cpp src/state.cpp src/look.cpp src/camera.cpp kit/knobs/knobs.cpp)
