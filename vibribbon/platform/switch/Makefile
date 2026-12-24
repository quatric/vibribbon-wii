# Switch build (devkitA64 + libnx + SDL2).   make switch [EXIT_SECONDS=n]
VARIANT := $(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
OBJ := build/obj-switch$(VARIANT)
OUT := build/switch$(VARIANT)
APP_DIR := sdmc:/switch/vibribbon/

DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
export PATH := $(DEVKITA64)/bin:$(DEVKITPRO)/tools/bin:$(PATH)
PREFIX := $(DEVKITA64)/bin/aarch64-none-elf-
CC  := $(PREFIX)gcc
CXX := $(PREFIX)g++
LIBNX ?= $(DEVKITPRO)/libnx
PORTS := $(DEVKITPRO)/portlibs/switch
INPUT := build/libs/libswitchinput
INPUT_LIB := $(INPUT)/lib/libswitchinput.a
PROG_LINK := 1

include platform/sdl/sources.mk

ARCH     := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
INC      := -Iplatform/switch/include -I$(INPUT)/include -I$(PORTS)/include/SDL2 -I$(PORTS)/include -I$(LIBNX)/include
CFLAGS   := -O3 $(ARCH) -D__SWITCH__ $(VIB_DEFS) $(INC) -ffunction-sections -fdata-sections -Wno-unused-result
CXXFLAGS := $(CFLAGS) -std=gnu++17
LTO      ?= -flto
LDFLAGS  := -specs=$(LIBNX)/switch.specs $(ARCH) -O3 $(LTO) -Wl,--gc-sections $(WRAP) -L$(INPUT)/lib \
            -L$(PORTS)/lib -L$(LIBNX)/lib
LIBS     := -lswitchinput -lSDL2 -lEGL -lglapi -ldrm_nouveau -lnx -lstdc++ -lpthread -lm

all: $(OUT)/vibribbon.nro
.DEFAULT_GOAL := all

$(OUT)/vibribbon.nro: $(OBJ)/vibribbon.elf
	mkdir -p $(OUT)
	$(DEVKITPRO)/tools/bin/nacptool --create "Vib-Ribbon" "quatric" "0.2.0" $(OBJ)/vibribbon.nacp
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(OBJ)/vibribbon.nacp --icon=$(LIBNX)/default_icon.jpg
$(OBJ)/vibribbon.elf: $(CORE_OBJS) $(INPUT_LIB)
	$(CXX) $(LDFLAGS) $(CORE_OBJS) $(LIBS) -o $@
$(INPUT_LIB):
	scripts/lib.sh libswitchinput
	$(MAKE) -C $(INPUT)

include platform/sdl/rules.mk
