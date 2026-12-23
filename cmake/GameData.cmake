# Stages only the files the game loads into <build>/gamedata. The desktop
# build reads that folder next to the executable; the web build packs it
# with --preload-file. The list lives in content/gamedata.txt so the
# content checker reads the same one, and nothing unused ships.
set(SHADOW_GAMEDATA_DIR "${CMAKE_BINARY_DIR}/gamedata")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/content/gamedata.txt")
file(STRINGS "${CMAKE_SOURCE_DIR}/content/gamedata.txt" _manifest_lines)
set(SHADOW_GAMEDATA_FILES)
foreach(_line IN LISTS _manifest_lines)
  string(STRIP "${_line}" _line)
  if(_line STREQUAL "" OR _line MATCHES "^#")
    continue()
  endif()
  list(APPEND SHADOW_GAMEDATA_FILES "${_line}")
endforeach()

set(SHADOW_GAMEDATA_STAGED)
foreach(_rel IN LISTS SHADOW_GAMEDATA_FILES)
  set(_src "${CMAKE_SOURCE_DIR}/${_rel}")
  set(_dst "${SHADOW_GAMEDATA_DIR}/${_rel}")
  if(NOT EXISTS "${_src}")
    message(FATAL_ERROR "Game data file is missing: ${_rel}")
  endif()
  add_custom_command(
    OUTPUT "${_dst}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_src}" "${_dst}"
    DEPENDS "${_src}"
    COMMENT "Staging ${_rel}"
    VERBATIM)
  list(APPEND SHADOW_GAMEDATA_STAGED "${_dst}")
endforeach()

add_custom_target(gamedata ALL DEPENDS ${SHADOW_GAMEDATA_STAGED})
