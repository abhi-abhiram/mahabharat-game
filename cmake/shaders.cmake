add_custom_target(shaders)
find_program(SPIRV_VAL spirv-val)

# Compiles the entry points `vs` and `fs` of a shader into <folder>/<name>.vs.spv and .fs.spv.
function(compile_shader file folder target)
  set(src ${CMAKE_SOURCE_DIR}/${file})
  get_filename_component(name ${file} NAME_WE)
  foreach(stage vs fs)
    set(out ${folder}/${name}.${stage}.spv)
    # SDL targets Vulkan 1.0. Validate that target in place of Slang's old-profile advisory.
    if(SPIRV_VAL)
      set(profile_flags -warnings-disable 50011)
      set(validate COMMAND ${SPIRV_VAL} --target-env vulkan1.0 ${out})
    endif()
    add_custom_command(
      OUTPUT ${out}
      COMMAND ${CMAKE_COMMAND} -E make_directory ${folder}
      COMMAND ${SLANGC} ${src} -entry ${stage} -target spirv -profile spirv_1_0 ${profile_flags}
              -matrix-layout-column-major -fvk-use-entrypoint-name -I ${CMAKE_SOURCE_DIR}/shaders -o ${out}
      ${validate}
      DEPENDS ${src} ${ARGN}
      COMMENT "slang ${name}.${stage}")
    list(APPEND outs ${out})
  endforeach()
  add_custom_target(${target} DEPENDS ${outs})
endfunction()

# One of the game's shaders, shaders/<name>.slang.
function(add_shader name)
  compile_shader(shaders/${name}.slang ${BIN_DIR}/shaders shader_${name} ${CMAKE_SOURCE_DIR}/shaders/common.slang)
  add_dependencies(shaders shader_${name})
endfunction()
