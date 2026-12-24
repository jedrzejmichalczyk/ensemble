include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
# Installed copies of the libraries are used when CMake can find them (CMAKE_PREFIX_PATH);
# otherwise pinned versions are downloaded and built.

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_INSTALL ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
if(EMSCRIPTEN)
  # WebGPU comes with SDL 3.6. Until that is released this is a day of its development: in the preview 3.5.2 water and smoke
  # are drawn over whatever stands before them. Desktops stay on the last release.
  FetchContent_Declare(SDL3 URL https://github.com/libsdl-org/SDL/archive/1c9049e0e89b8492e4d90af4fe588eef1250c393.tar.gz SYSTEM)
  set(SDL_WEBGPU ON CACHE BOOL "" FORCE)
  set(SDL_EMSCRIPTEN_PERSISTENT_PATH /storage CACHE STRING "" FORCE)   # where saves outlive the page
else()
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.22 GIT_SHALLOW TRUE SYSTEM FIND_PACKAGE_ARGS 3.4)
endif()
FetchContent_Declare(glm GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.3 GIT_SHALLOW TRUE SYSTEM FIND_PACKAGE_ARGS 1.0)

# glslang compiles our GLSL to SPIR-V at build time (host tool only, never shipped). For a browser this build cannot make
# tools that run here, so an installed one is used, and naga (cargo install naga-cli) goes on to WGSL.
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL ON CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glslang GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
  GIT_TAG 16.7.0 GIT_SHALLOW TRUE SYSTEM FIND_PACKAGE_ARGS 16)

FetchContent_Declare(stb_src GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7)

set(deps SDL3 glm glslang stb_src)
if(EMSCRIPTEN)
  list(REMOVE_ITEM deps glslang)
  find_program(GLSLANG_EXE NAMES glslang glslangValidator REQUIRED)
  find_program(NAGA_EXE naga HINTS $ENV{HOME}/.cargo/bin REQUIRED)
elseif(APPLE)
  # Metal consumes MSL, so SPIR-V takes one more hop through SPIRV-Cross.
  set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(spirv_cross GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git
    GIT_TAG vulkan-sdk-1.4.370.0 GIT_SHALLOW TRUE SYSTEM)
  list(APPEND deps spirv_cross)
endif()
FetchContent_MakeAvailable(${deps})

if(EMSCRIPTEN)
  # found above
elseif(TARGET glslang::glslang-standalone)
  set(GLSLANG_EXE glslang::glslang-standalone)
else()
  set(GLSLANG_EXE glslang-standalone)
endif()

add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_src_SOURCE_DIR})
