# SPDX-License-Identifier: MIT

if(CONFIG_EYELASH_ROLLER)
  zephyr_library()
  zephyr_library_sources(drivers/sensor/eyelash_roller.c)
endif()
