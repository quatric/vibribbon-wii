# Wii build (devkitPPC + libogc).   make wii [EXIT_SECONDS=n]
BUILD_GEN := build
OBJ := build/obj-wii$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
OUT := build/wii$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
include common.mk

DEVKITPRO ?= /opt/devkitpro
DEVKITPPC ?= $(DEVKITPRO)/devkitPPC
export PATH := $(DEVKITPPC)/bin:$(DEVKITPRO)/tools/bin:$(PATH)
CC  := $(DEVKITPPC)/bin/powerpc-eabi-gcc
CXX := $(DEVKITPPC)/bin/powerpc-eabi-g++
# devkitPro's libogc: libogc2 builds hang in SYS_Init under Dolphin.
LIBOGC ?= $(DEVKITPRO)/libogc
INPUT  := build/libs/libwiiinput

MACH     := -mrvl -mcpu=750 -meabi -mhard-float
INC      := -Iplatform/wii $(COMMON_INC) -I$(INPUT)/include -I$(LIBOGC)/include -I$(DEVKITPRO)/portlibs/ppc/include
CFLAGS   := -O2 $(MACH) -DGEKKO -DPSX_WII=1 $(COMMON_DEFS) $(INC) -ffunction-sections -fdata-sections -Wno-unused-result
CXXFLAGS := $(CFLAGS) -std=gnu++17
LDFLAGS  := $(MACH) -Wl,--gc-sections -L$(INPUT)/lib -L$(LIBOGC)/lib/wii -L$(DEVKITPRO)/portlibs/ppc/lib
LIBS     := -linput-wii -lwiikeyboard -lfat -lz -lwiiuse -lbte -logc -lm

PLAT_OBJS := $(patsubst platform/wii/%.c,$(OBJ)/plat_%.o,$(wildcard platform/wii/*.c))

all: $(OUT)/boot.dol

$(OUT)/boot.dol: $(OBJ)/vibribbon.elf
	mkdir -p $(OUT)
	$(DEVKITPRO)/tools/bin/elf2dol $< $@
$(OBJ)/vibribbon.elf: $(CORE_OBJS) $(PLAT_OBJS) $(INPUT)/lib/libinput-wii.a
	$(CXX) $(LDFLAGS) $(CORE_OBJS) $(PLAT_OBJS) $(LIBS) -o $@

$(INPUT)/lib/libinput-wii.a:
	scripts/lib.sh libwiiinput
	$(MAKE) -C $(INPUT) LIBOGC=$(LIBOGC)

$(eval $(CORE_RULES))
# MEM1 is 24 MB and holds all of the code: build the recompiled game for size.
$(OBJ)/gen_%.o: CFLAGS += -Os
$(OBJ)/plat_%.o: platform/wii/%.c $(INPUT)/lib/libinput-wii.a | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
.DEFAULT_GOAL := all
