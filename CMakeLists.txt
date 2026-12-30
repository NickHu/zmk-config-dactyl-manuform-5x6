if(CONFIG_DT_HAS_PIXART_PMW3389_ENABLED)
  # Extract only the bytes from the pinned Arduino example, without AVR headers.
  file(READ "${ZMK_CONFIG}/../deps/PMW3389DM/Arduino Examples/PMW3389DM-Interrupt/SROM.ino" srom)
  string(REGEX MATCHALL "0x[0-9a-fA-F][0-9a-fA-F]" bytes "${srom}")
  list(JOIN bytes "," data)
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/srom.inc" "${data}")
  zephyr_library()
  zephyr_library_include_directories(${CMAKE_CURRENT_BINARY_DIR})
  zephyr_library_sources(drivers/pmw3389.c)
endif()

target_sources_ifdef(CONFIG_DT_HAS_ZMK_INPUT_PROCESSOR_MOD_GUARD_ENABLED app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/drivers/mod_guard.c)
target_sources_ifdef(CONFIG_DT_HAS_DACTYL_TRACKBALL_CARET_ENABLED app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/drivers/trackball_caret.c)
