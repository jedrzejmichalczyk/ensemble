# Compiles shaders/*.{vert,frag} to SPIR-V (and on to MSL on Apple platforms, or to WGSL for browsers).
set(ENSEMBLE_SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)

function(ensemble_shaders target dir)
  file(GLOB sources CONFIGURE_DEPENDS ${dir}/*.vert ${dir}/*.frag)
  file(GLOB includes CONFIGURE_DEPENDS ${dir}/*.glsl)
  set(spirv ${ENSEMBLE_SHADER_DIR})
  set(defines)
  if(EMSCRIPTEN)                    # only a step on the way there: not shipped
    set(spirv ${CMAKE_BINARY_DIR}/spirv)
    set(defines -DBROWSER)
  endif()
  file(MAKE_DIRECTORY ${ENSEMBLE_SHADER_DIR} ${spirv})
  set(outputs)
  foreach(src ${sources})
    get_filename_component(name ${src} NAME)
    set(spv ${spirv}/${name}.spv)
    add_custom_command(OUTPUT ${spv}
      COMMAND ${GLSLANG_EXE} -V --quiet ${defines} -I${dir} -o ${spv} ${src}
      DEPENDS ${src} ${includes} ${GLSLANG_EXE}
      COMMENT "SPIR-V ${name}" VERBATIM)
    list(APPEND outputs ${spv})
    if(EMSCRIPTEN)
      set(wgsl ${ENSEMBLE_SHADER_DIR}/${name}.wgsl)
      add_custom_command(OUTPUT ${wgsl}
        COMMAND ${CMAKE_COMMAND} -DNAGA=${NAGA_EXE} -DIN=${spv} -DOUT=${wgsl} -P ${CMAKE_SOURCE_DIR}/cmake/Wgsl.cmake
        DEPENDS ${spv} ${CMAKE_SOURCE_DIR}/cmake/Wgsl.cmake COMMENT "WGSL ${name}" VERBATIM)
      list(APPEND outputs ${wgsl})
    elseif(APPLE)
      set(msl ${ENSEMBLE_SHADER_DIR}/${name}.msl)
      add_custom_command(OUTPUT ${msl}
        COMMAND spirv-cross ${spv} --msl --msl-version 20100 --msl-decoration-binding --output ${msl}
        DEPENDS ${spv} spirv-cross COMMENT "MSL ${name}" VERBATIM)
      list(APPEND outputs ${msl})
    endif()
  endforeach()
  set(ENSEMBLE_SHADERS ${outputs} PARENT_SCOPE)
  add_custom_target(shaders DEPENDS ${outputs})
  add_dependencies(${target} shaders)
endfunction()
