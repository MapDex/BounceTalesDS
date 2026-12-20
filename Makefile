BLOCKSDS ?= /opt/blocksds/core
BLOCKSDSEXT ?= /opt/blocksds/external
WONDERFUL_TOOLCHAIN ?= /opt/wonderful

NAME := BounceTalesDS
GAME_TITLE := Bounce Tales
GAME_SUBTITLE := Nintendo DS
GAME_AUTHOR := MapDex
GAME_ICON := icon.png

SOURCEDIRS := source
INCLUDEDIRS := source_gen
NITROFSDIR := nitrofs

ARM7ELF := $(BLOCKSDS)/sys/arm7/main_core/arm7_maxmod.elf
LIBS := -lmm9 -lnds9
LIBDIRS := $(BLOCKSDS)/libs/maxmod $(BLOCKSDS)/libs/libnds
DEFINES := -DPICOLIBC_LONG_LONG_PRINTF_SCANF

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
