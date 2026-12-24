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
  src/main.cpp
  src/app.cpp
  src/camera.cpp
  src/input.cpp
  src/knobs.cpp
  src/look.cpp
  src/image.cpp
  src/mesh.cpp
  src/model.cpp
  src/renderer.cpp
  src/scene.cpp
  src/shadow.cpp
  src/state.cpp
  src/rhi/sdlgpu/rhi.cpp
  src/rhi/sdlgpu/ui.cpp
)
target_include_directories(game PRIVATE src)
target_link_libraries(game PRIVATE SDL3::SDL3 glm::glm imgui fastgltf::fastgltf stb)
target_compile_definitions(game PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)
# Designated initializers leave defaulted fields out on purpose.
target_compile_options(game PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
set_target_properties(game PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${BIN_DIR} COMPILE_WARNING_AS_ERROR ON)
add_dependencies(game shaders)

# Built and run by ./check.
add_executable(knobs_test EXCLUDE_FROM_ALL
  tests/knobs_test.cpp src/knobs.cpp src/state.cpp src/look.cpp src/camera.cpp)
target_include_directories(knobs_test PRIVATE src)
target_link_libraries(knobs_test PRIVATE glm::glm imgui)
target_compile_definitions(knobs_test PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)
target_compile_options(knobs_test PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers -fsanitize=address,undefined)
target_link_options(knobs_test PRIVATE -fsanitize=address,undefined)
set_target_properties(knobs_test PROPERTIES COMPILE_WARNING_AS_ERROR ON)
