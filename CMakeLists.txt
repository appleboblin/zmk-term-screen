zephyr_include_directories(include)
zephyr_library()

# &dscr (PLAN 5.1): in every image that compiles the keymap, a no-op without
# the term_screen shield.
zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
zephyr_library_sources(src/behavior_dscr.c)

if(CONFIG_SHIELD_TERM_SCREEN)

        add_subdirectory(${ZEPHYR_CURRENT_MODULE_DIR}/drivers/display)

endif()