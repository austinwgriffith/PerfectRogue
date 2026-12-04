# Copy only built-in data. Runtime mods, personal head banks and presets are
# loaded from the player's installation and are never release inputs.
if(NOT DEFINED DEST OR DEST STREQUAL "")
  message(FATAL_ERROR "CopyReleaseData requires DEST")
endif()
get_filename_component(DEST "${DEST}" ABSOLUTE)

set(data "${CMAKE_CURRENT_LIST_DIR}/../port/data")
foreach(dir IN ITEMS "${data}" "${data}/sounds" "${data}/spawns" "${data}/builtin-female-heads")
  if(IS_SYMLINK "${dir}")
    message(FATAL_ERROR "Linked release data directory: ${dir}")
  endif()
endforeach()

function(copy_release_file relative)
  set(file "${data}/${relative}")
  if(NOT EXISTS "${file}" OR IS_DIRECTORY "${file}" OR IS_SYMLINK "${file}")
    message(FATAL_ERROR "Expected a regular release data file: ${relative}")
  endif()
  get_filename_component(destdir "${DEST}/${relative}" DIRECTORY)
  file(COPY "${file}" DESTINATION "${destdir}")
endfunction()

copy_release_file("sounds/scream.wav")
foreach(texture IN ITEMS
    11_05a9.bin 11_05aa.bin 11_05ab.bin
    12_0d3f.bin 12_0d40.bin 12_0d41.bin
    13_05ec.bin 13_05ed.bin 13_05ee.bin)
  copy_release_file("builtin-female-heads/${texture}")
endforeach()
file(GLOB stages LIST_DIRECTORIES true "${data}/spawns/stage_*")
foreach(stage IN LISTS stages)
  get_filename_component(name "${stage}" NAME)
  if(name MATCHES "^stage_[0-9a-f][0-9a-f]$" AND EXISTS "${stage}/Default.txt")
    if(IS_SYMLINK "${stage}")
      message(FATAL_ERROR "Linked release spawn directory: ${name}")
    endif()
    copy_release_file("spawns/${name}/Default.txt")
  endif()
endforeach()
