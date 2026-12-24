# Wii U build (devkitPPC + wut + SDL2).   make wiiu [EXIT_SECONDS=n]
BUILD_GEN := build
OBJ := build/obj-wiiu$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
OUT := build/wiiu$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
include common.mk

DEVKITPRO ?= /opt/devkitpro
DEVKITPPC ?= $(DEVKITPRO)/devkitPPC
export PATH := $(DEVKITPPC)/bin:$(DEVKITPRO)/tools/bin:$(PATH)
CC  := $(DEVKITPPC)/bin/powerpc-eabi-gcc
CXX := $(DEVKITPPC)/bin/powerpc-eabi-g++
WUT   ?= $(DEVKITPRO)/wut
PORTS := $(DEVKITPRO)/portlibs/wiiu
INPUT := build/libs/libwiiuinput

MACH     := -mcpu=750 -meabi -mhard-float
INC      := $(COMMON_INC) -I$(INPUT)/include -I$(PORTS)/include/SDL2 -I$(PORTS)/include \
            -I$(DEVKITPRO)/portlibs/ppc/include -I$(WUT)/include
CFLAGS   := -O2 $(MACH) -D__WIIU__ -D__WUT__ -DPSX_WIIU=1 $(COMMON_DEFS) $(INC) \
            -ffunction-sections -fdata-sections -Wno-unused-result
CXXFLAGS := $(CFLAGS) -std=gnu++17
LDFLAGS  := $(MACH) -specs=$(WUT)/share/wut.specs -Wl,--gc-sections -L$(INPUT)/lib -L$(PORTS)/lib \
            -L$(DEVKITPRO)/portlibs/ppc/lib -L$(WUT)/lib
LIBS     := -linput-wiiu -lSDL2 -lz -lwut -lm

all: $(OUT)/vibribbon.wuhb

$(OUT)/vibribbon.wuhb: $(OBJ)/vibribbon.rpx
	mkdir -p $(OUT)
	cp $< $(OUT)/vibribbon.rpx
	$(DEVKITPRO)/tools/bin/wuhbtool $< $@ --name="Vib-Ribbon" --short-name="Vib-Ribbon" --author="quatric"
$(OBJ)/vibribbon.rpx: $(OBJ)/vibribbon.elf
	cp $< $<.strip
	$(DEVKITPPC)/bin/powerpc-eabi-strip -g $<.strip
	$(DEVKITPRO)/tools/bin/elf2rpl $<.strip $@
$(OBJ)/vibribbon.elf: $(CORE_OBJS) $(OBJ)/plat_main.o $(INPUT)/lib/libinput-wiiu.a
	$(CXX) $(LDFLAGS) $(CORE_OBJS) $(OBJ)/plat_main.o $(LIBS) -o $@

$(INPUT)/lib/libinput-wiiu.a:
	scripts/lib.sh libwiiuinput
	$(MAKE) -C $(INPUT)

$(eval $(CORE_RULES))
$(OBJ)/plat_%.o: platform/sdl/%.c $(INPUT)/lib/libinput-wiiu.a | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
.DEFAULT_GOAL := all
