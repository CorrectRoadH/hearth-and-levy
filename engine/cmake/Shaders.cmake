# Compiles every entry point of the shaders to SPIR-V and turns it into a header, so that the library
# is a single file. An entry point is a line such as:  // entry: lightMain compute
# Those that end with "rays" exist twice: lightMain walks voxels, lightMainHardware uses ray tracing hardware.
function(iso_embed_shaders target)
  if(ISO_SPIRV)
    if(NOT EXISTS "${ISO_SPIRV}/all.hpp")
      message(FATAL_ERROR "ISO_SPIRV does not hold generated shader headers")
    endif()
    target_include_directories(${target} PRIVATE "${ISO_SPIRV}")
    return()
  endif()
  set(folder ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
  set(out ${CMAKE_CURRENT_BINARY_DIR}/shaders)
  file(MAKE_DIRECTORY ${out})
  file(GLOB modules CONFIGURE_DEPENDS ${folder}/*.slang)
  set(headers)
  set(list "#pragma once\n#include <cstdint>\n#include <span>\n\n")
  foreach(module ${modules})
    get_filename_component(name ${module} NAME_WE)
    file(STRINGS ${module} entries REGEX "^// entry: ")
    foreach(entry ${entries})
      string(REGEX REPLACE "^// entry: ([A-Za-z0-9_]+) ([a-z]+) *([a-z]*).*$" "\\1;\\2;\\3" parts "${entry}")
      list(GET parts 0 function)
      list(GET parts 1 stage)
      list(GET parts 2 kind)
      set(variants ${function})
      if(kind STREQUAL "rays")
        list(APPEND variants ${function}Hardware)
      endif()
      foreach(variant ${variants})
        set(header ${out}/${variant}.h)
        set(defines)
        if(NOT variant STREQUAL function)
          set(defines -D HARDWARE_RAYS)
        endif()
        add_custom_command(
          OUTPUT ${header}
          COMMAND ${SLANGC} ${module} -entry ${function} -stage ${stage} ${defines} -target spirv -profile spirv_1_6
                  -fvk-use-entrypoint-name -matrix-layout-row-major -O3 -warnings-disable 41012 -I ${folder}
                  -source-embed-style u32 -source-embed-name ${variant}_spirv -o ${header}
          DEPENDS ${modules}
          COMMENT "Shader ${name}: ${variant}"
          VERBATIM)
        list(APPEND headers ${header})
        string(APPEND list "#include \"${variant}.h\"\n")
      endforeach()
    endforeach()
  endforeach()
  file(GENERATE OUTPUT ${out}/all.hpp CONTENT "${list}")
  target_sources(${target} PRIVATE ${headers})
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/shaders)
endfunction()
