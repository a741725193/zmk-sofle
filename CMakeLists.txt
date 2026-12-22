# SPDX-License-Identifier: MIT

if(CONFIG_EYELASH_DEBOUNCE_ADJUST)
  target_sources(app PRIVATE
    src/debounce/eyelash_debounce.c
    src/behaviors/behavior_debounce_adjust.c
  )
  target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  # Intercept every kscan driver's debounce update and substitute the runtime
  # value instead of the compile-time one, without patching ZMK itself.
  target_link_options(app PRIVATE "-Wl,--wrap=zmk_debounce_update")
endif()

if(CONFIG_EYELASH_ROLLER)
  zephyr_library()
  zephyr_library_sources(drivers/sensor/eyelash_roller.c)
endif()

if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL AND CONFIG_ZMK_STUDIO_TRANSPORT_BLE)
  target_sources(app PRIVATE
    src/behaviors/behavior_studio_adv.c
    src/studio/ble_profile_guard.c
    src/studio/host_params.c
  )
  if(CONFIG_SHIELD_NICE_VIEW)
    target_include_directories(app PRIVATE ${APPLICATION_SOURCE_DIR}/boards/shields/nice_view)
  endif()
  zephyr_link_libraries("-Wl,--wrap=zmk_ble_prof_select" "-Wl,--wrap=bt_conn_le_param_update")
endif()
