# Desktop build of the Wii U / Switch host, for testing it without a console.
#   make host [EXIT_SECONDS=30]; run it from a folder holding bios.bin,
#   text*.bin and disc/. Needs SDL2 (sdl2-config).
VARIANT := $(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
OBJ := build/obj-host$(VARIANT)
APP_DIR := ./
CC  ?= cc
CXX ?= c++
INPUT_LIB :=

include platform/sdl/sources.mk

CFLAGS   := -O2 -g $(VIB_DEFS) -Iplatform/host/include $(shell sdl2-config --cflags) \
            -ffunction-sections -fdata-sections -w
CXXFLAGS := $(CFLAGS) -std=gnu++17
LTO      :=

all: $(OBJ)/vibribbon-host
.DEFAULT_GOAL := all
$(OBJ)/vibribbon-host: $(CORE_OBJS)
	$(CXX) $^ -Wl,-dead_strip $(shell sdl2-config --libs) -lz -lm -o $@

include platform/sdl/rules.mk

# Apple ld has no --wrap: rename the runtime's definitions and give the
# wrappers their names.
$(OBJ)/rt_psx_cycles.o: CFLAGS += -Dpsx_idle_note_check=vib_replaced_idle_note_check
$(OBJ)/rt_crash_trace.o: CFLAGS += -Dpsx_fatal_halt=vib_replaced_fatal_halt -Dpsx_crash_trace_dump=vib_replaced_crash_dump
$(OBJ)/wii_idle.o: CFLAGS += -D__wrap_psx_idle_note_check=psx_idle_note_check
$(OBJ)/wii_stubs.o: CFLAGS += -D__wrap_psx_fatal_halt=psx_fatal_halt -D__wrap_psx_crash_trace_dump=psx_crash_trace_dump
