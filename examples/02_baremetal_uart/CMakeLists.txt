# Layer 4 User Application Module: 02_baremetal_uart
#
# Strict isolation: Links ONLY modos_public_api (include/kernel/public/) so the
# application cannot access kernel/internal, hal/, arch/, soc/, or boards/.

add_library(modos_app STATIC
    main.c
)

target_link_libraries(modos_app PRIVATE modos_public_api)
