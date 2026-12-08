if(CONFIG_ZMK_DISPLAY)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/nerv_display.c)
endif()
