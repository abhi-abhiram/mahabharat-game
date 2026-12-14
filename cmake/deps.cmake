include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

CPMFindPackage(NAME SDL3 GITHUB_REPOSITORY libsdl-org/SDL GIT_TAG release-3.4.22
  OPTIONS "SDL_TEST_LIBRARY OFF" "SDL_EXAMPLES OFF")

CPMFindPackage(NAME glm GITHUB_REPOSITORY g-truc/glm GIT_TAG 1.0.3)

CPMAddPackage(NAME imgui GITHUB_REPOSITORY ocornut/imgui GIT_TAG v1.93.1 DOWNLOAD_ONLY YES)
add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlgpu3.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3)

find_program(SLANGC slangc)
if(NOT SLANGC)
  if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Install slangc (https://github.com/shader-slang/slang/releases) and put it on PATH")
  endif()
  CPMAddPackage(NAME slang
    URL https://github.com/shader-slang/slang/releases/download/v2026.24/slang-2026.24-linux-x86_64.tar.gz
    DOWNLOAD_ONLY YES)
  set(SLANGC ${slang_SOURCE_DIR}/bin/slangc)
endif()

CPMAddPackage(NAME fastgltf GITHUB_REPOSITORY spnda/fastgltf GIT_TAG v1.0.2
  OPTIONS "FASTGLTF_COMPILE_AS_CPP20 ON")

CPMAddPackage(NAME stb GITHUB_REPOSITORY nothings/stb GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7 DOWNLOAD_ONLY YES)
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})
