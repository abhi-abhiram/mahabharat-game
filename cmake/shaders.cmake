add_custom_target(shaders)

# Each shaders/<name>.slang has entry points `vs` and `fs`.
function(add_shader name)
  set(src ${CMAKE_SOURCE_DIR}/shaders/${name}.slang)
  foreach(stage vs fs)
    set(out ${BIN_DIR}/shaders/${name}.${stage}.spv)
    add_custom_command(
      OUTPUT ${out}
      COMMAND ${CMAKE_COMMAND} -E make_directory ${BIN_DIR}/shaders
      COMMAND ${SLANGC} ${src} -entry ${stage} -target spirv -profile spirv_1_0
              -matrix-layout-column-major -fvk-use-entrypoint-name -I ${CMAKE_SOURCE_DIR}/shaders -o ${out}
      DEPENDS ${src} ${CMAKE_SOURCE_DIR}/shaders/common.slang
      COMMENT "slang ${name}.${stage}")
    list(APPEND outs ${out})
  endforeach()
  add_custom_target(shader_${name} DEPENDS ${outs})
  add_dependencies(shaders shader_${name})
endfunction()
