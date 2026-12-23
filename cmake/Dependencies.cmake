include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
# Installed copies of the libraries are used when CMake can find them (CMAKE_PREFIX_PATH);
# otherwise pinned versions are downloaded and built.

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_INSTALL ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.4.22 GIT_SHALLOW TRUE SYSTEM FIND_PACKAGE_ARGS 3.4)
FetchContent_Declare(glm GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.3 GIT_SHALLOW TRUE SYSTEM FIND_PACKAGE_ARGS 1.0)

# glslang compiles our GLSL to SPIR-V at build time (host tool only, never shipped).
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL ON CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glslang GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
  GIT_TAG 16.7.0 GIT_SHALLOW TRUE SYSTEM FIND_PACKAGE_ARGS 15)

FetchContent_Declare(stb_src GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7)

set(deps SDL3 glm glslang stb_src)
if(APPLE)
  # Metal consumes MSL, so SPIR-V takes one more hop through SPIRV-Cross.
  set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(spirv_cross GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git
    GIT_TAG vulkan-sdk-1.4.370.0 GIT_SHALLOW TRUE SYSTEM)
  list(APPEND deps spirv_cross)
endif()
FetchContent_MakeAvailable(${deps})

if(TARGET glslang::glslang-standalone)
  set(GLSLANG_EXE glslang::glslang-standalone)
else()
  set(GLSLANG_EXE glslang-standalone)
endif()

add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_src_SOURCE_DIR})
