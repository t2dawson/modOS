# Layer 0 Board Module: TI LM3S6965EVB
#
# Registers board_config.h and linker.ld for Layer 0/1 and final ELF linkage.

modos_define_board(
    NAME lm3s6965evb
    LINKER_SCRIPT linker.ld
    BOARD_CONFIG_H board_config.h
)
