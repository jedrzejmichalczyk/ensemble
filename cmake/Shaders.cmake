# Compiles shaders/*.{vert,frag} to SPIR-V (and to MSL on Apple platforms).
set(ENSEMBLE_SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)

function(ensemble_shaders target dir)
  file(GLOB sources CONFIGURE_DEPENDS ${dir}/*.vert ${dir}/*.frag)
  file(GLOB includes CONFIGURE_DEPENDS ${dir}/*.glsl)
  file(MAKE_DIRECTORY ${ENSEMBLE_SHADER_DIR})
  set(outputs)
  foreach(src ${sources})
    get_filename_component(name ${src} NAME)
    set(spv ${ENSEMBLE_SHADER_DIR}/${name}.spv)
    add_custom_command(OUTPUT ${spv}
      COMMAND ${GLSLANG_EXE} -V --quiet -I${dir} -o ${spv} ${src}
      DEPENDS ${src} ${includes} ${GLSLANG_EXE}
      COMMENT "SPIR-V ${name}" VERBATIM)
    list(APPEND outputs ${spv})
    if(APPLE)
      set(msl ${ENSEMBLE_SHADER_DIR}/${name}.msl)
      add_custom_command(OUTPUT ${msl}
        COMMAND spirv-cross ${spv} --msl --msl-version 20100 --msl-decoration-binding --output ${msl}
        DEPENDS ${spv} spirv-cross COMMENT "MSL ${name}" VERBATIM)
      list(APPEND outputs ${msl})
    endif()
  endforeach()
  add_custom_target(shaders DEPENDS ${outputs})
  add_dependencies(${target} shaders)
endfunction()
