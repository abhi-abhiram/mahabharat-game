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

add_shader(mesh)

add_executable(game
  src/main.cpp
  src/app.cpp
  src/camera.cpp
  src/input.cpp
  src/mesh.cpp
  src/renderer.cpp
  src/scene.cpp
  src/state.cpp
  src/rhi/sdlgpu/rhi.cpp
  src/rhi/sdlgpu/ui.cpp
)
target_include_directories(game PRIVATE src)
target_link_libraries(game PRIVATE SDL3::SDL3 glm::glm imgui)
target_compile_definitions(game PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)
target_compile_options(game PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(game PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${BIN_DIR})
add_dependencies(game shaders)
