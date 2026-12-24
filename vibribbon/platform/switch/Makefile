# Switch build (devkitA64 + libnx + SDL2).   make switch [EXIT_SECONDS=n]
BUILD_GEN := build
OBJ := build/obj-switch$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
OUT := build/switch$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
include common.mk

DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
export PATH := $(DEVKITA64)/bin:$(DEVKITPRO)/tools/bin:$(PATH)
CC  := $(DEVKITA64)/bin/aarch64-none-elf-gcc
CXX := $(DEVKITA64)/bin/aarch64-none-elf-g++
LIBNX ?= $(DEVKITPRO)/libnx
PORTS := $(DEVKITPRO)/portlibs/switch
INPUT := build/libs/libswitchinput

ARCH     := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
INC      := -Iplatform/switch/include $(COMMON_INC) -I$(INPUT)/include -I$(PORTS)/include/SDL2 -I$(PORTS)/include -I$(LIBNX)/include
CFLAGS   := -O2 $(ARCH) -D__SWITCH__ -DPSX_SWITCH=1 $(COMMON_DEFS) $(INC) \
            -ffunction-sections -fdata-sections -Wno-unused-result
CXXFLAGS := $(CFLAGS) -std=gnu++17
LDFLAGS  := -specs=$(LIBNX)/switch.specs $(ARCH) -Wl,--gc-sections -L$(INPUT)/lib -L$(PORTS)/lib -L$(LIBNX)/lib
LIBS     := -lswitchinput -lSDL2 -lEGL -lglapi -ldrm_nouveau -lnx -lstdc++ -lpthread -lm

all: $(OUT)/vibribbon.nro

$(OUT)/vibribbon.nro: $(OBJ)/vibribbon.elf
	mkdir -p $(OUT)
	$(DEVKITPRO)/tools/bin/nacptool --create "Vib-Ribbon" "quatric" "1.0.0" $(OBJ)/vibribbon.nacp
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(OBJ)/vibribbon.nacp --icon=$(LIBNX)/default_icon.jpg
$(OBJ)/vibribbon.elf: $(CORE_OBJS) $(OBJ)/plat_main.o $(INPUT)/lib/libswitchinput.a
	$(CXX) $(LDFLAGS) $(CORE_OBJS) $(OBJ)/plat_main.o $(LIBS) -o $@

$(INPUT)/lib/libswitchinput.a:
	scripts/lib.sh libswitchinput
	$(MAKE) -C $(INPUT)

$(eval $(CORE_RULES))
$(OBJ)/plat_%.o: platform/sdl/%.c $(INPUT)/lib/libswitchinput.a | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
.DEFAULT_GOAL := all
