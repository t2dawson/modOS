# Layer 3 Device Drivers Module (modos_drivers)
#
# Layer 3 boundary: Compiles swappable driver sources (MOD_DRIVER_SRCS) that
# auto-register via .mod_init.2 using Layer 2 device/module contracts and Layer 1
# HAL primitives. When MOD_DRIVER_SRCS is empty, no library is created and
# os_puts() falls back to hal_uart_puts().

if(MOD_DRIVER_SRCS)
    add_library(modos_drivers STATIC ${MOD_DRIVER_SRCS})

    target_include_directories(modos_drivers PRIVATE
        "${_MOD_INC_ROOT}/kernel_internal"
        "${_MOD_INC_ROOT}/kernel_public"
        "${_MOD_INC_ROOT}/hal"
        "${_MOD_BOARD_DIR}"
    )

    target_link_libraries(modos_drivers PRIVATE modos_config)
endif()
