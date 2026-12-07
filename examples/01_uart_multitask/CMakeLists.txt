# Layer 4 User Application Module: 01_uart_multitask
#
# Strict isolation: modos_app receives ONLY include/kernel/public headers
# (via modos_public_api) and has zero visibility into kernel/internal, hal/,
# arch/, soc/, or boards/.

add_library(modos_app STATIC
    main.c
)

if(TARGET modos_public_api)
    target_link_libraries(modos_app PRIVATE modos_public_api)
elseif(DEFINED MODOS_PUBLIC_INCLUDE_DIR)
    target_include_directories(modos_app PRIVATE "${MODOS_PUBLIC_INCLUDE_DIR}")
else()
    target_include_directories(modos_app PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../include/kernel/public"
    )
endif()
