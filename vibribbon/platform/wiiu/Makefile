# Wii U build (devkitPPC + wut + SDL2).   make wiiu [EXIT_SECONDS=n]
VARIANT := $(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
OBJ := build/obj-wiiu$(VARIANT)
OUT := build/wiiu$(VARIANT)
APP_DIR := fs:/vol/external01/wiiu/apps/vibribbon/

DEVKITPRO ?= /opt/devkitpro
DEVKITPPC ?= $(DEVKITPRO)/devkitPPC
export PATH := $(DEVKITPPC)/bin:$(DEVKITPRO)/tools/bin:$(PATH)
PREFIX := $(DEVKITPPC)/bin/powerpc-eabi-
CC  := $(PREFIX)gcc
CXX := $(PREFIX)g++
WUT   ?= $(DEVKITPRO)/wut
PORTS := $(DEVKITPRO)/portlibs/wiiu
INPUT := build/libs/libwiiuinput
INPUT_LIB := $(INPUT)/lib/libinput-wiiu.a
PROG_LINK := 1

include platform/sdl/sources.mk

MACH     := -mcpu=750 -meabi -mhard-float
INC      := -I$(INPUT)/include -I$(PORTS)/include/SDL2 -I$(PORTS)/include \
            -I$(DEVKITPRO)/portlibs/ppc/include -I$(WUT)/include
CFLAGS   := -O3 $(MACH) -D__WIIU__ -D__WUT__ $(VIB_DEFS) $(INC) -ffunction-sections -fdata-sections \
            -Wno-unused-result
CXXFLAGS := $(CFLAGS) -std=gnu++17
LTO      ?= -flto
LDFLAGS  := $(MACH) -O3 $(LTO) -specs=$(WUT)/share/wut.specs -Wl,--gc-sections $(WRAP) -L$(INPUT)/lib \
            -L$(PORTS)/lib -L$(DEVKITPRO)/portlibs/ppc/lib -L$(WUT)/lib
LIBS     := -linput-wiiu -lSDL2 -lz -lwut -lm

all: $(OUT)/vibribbon.wuhb
.DEFAULT_GOAL := all

$(OUT)/vibribbon.wuhb: $(OBJ)/vibribbon.rpx
	mkdir -p $(OUT)
	cp $< $(OUT)/vibribbon.rpx
	$(DEVKITPRO)/tools/bin/wuhbtool $< $@ --name="Vib-Ribbon" --short-name="Vib-Ribbon" --author="quatric"
$(OBJ)/vibribbon.rpx: $(OBJ)/vibribbon.elf
	cp $< $<.strip
	$(PREFIX)strip -g $<.strip
	$(DEVKITPRO)/tools/bin/elf2rpl $<.strip $@
$(OBJ)/vibribbon.elf: $(CORE_OBJS) $(INPUT_LIB)
	$(CXX) $(LDFLAGS) $(CORE_OBJS) $(LIBS) -o $@
$(INPUT_LIB):
	scripts/lib.sh libwiiuinput
	$(MAKE) -C $(INPUT)

include platform/sdl/rules.mk
