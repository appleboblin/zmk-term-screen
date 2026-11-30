# Simulator-only sources (see sim/README.md).
if(CONFIG_BOARD_NATIVE_SIM)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/sim_stubs.c)
  # zephyr,fake-pwm (backlight stand-in) needs fff.h from the test framework.
  zephyr_include_directories(${ZEPHYR_BASE}/subsys/testsuite/include)
endif()
