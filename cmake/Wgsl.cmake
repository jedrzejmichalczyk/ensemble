# SPIR-V to the WGSL that browsers read, by way of naga. A script: cmake -DNAGA= -DIN= -DOUT= -P Wgsl.cmake
if(IN MATCHES "\\.vert\\.spv$")
  set(flags --keep-coordinate-space)            # else naga turns the picture over, and SDL has done that already
endif()
execute_process(COMMAND ${NAGA} ${flags} ${IN} ${OUT} RESULT_VARIABLE failed OUTPUT_VARIABLE log ERROR_VARIABLE log)
if(failed)
  message(FATAL_ERROR "naga ${IN}\n${log}")
endif()
if(IN MATCHES "\\.frag\\.spv$")
  file(READ ${OUT} code)
  # see shaders/cover.glsl
  string(REGEX REPLACE "@location\\(7\\)( @interpolate\\([a-z, ]*\\))?" "@builtin(sample_mask)" code "${code}")
  # Our textures have no smaller copies, so it does not matter that some are read inside a branch.
  file(WRITE ${OUT} "diagnostic(off, derivative_uniformity);\n${code}")
endif()
