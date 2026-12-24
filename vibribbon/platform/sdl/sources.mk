# The Wii build's sources, minus its libogc video, start-up and USB CD files.
FW    := build/psxrecomp
RT    := $(FW)/runtime
GEN   := build/gen

RT_C := $(shell sed -n '/^RT_C :=/,/[^\\]$$/p' Makefile | sed 's/^RT_C :=//; s/\\$$//')
RT_CXX := $(shell sed -n 's/^RT_CXX := //p' Makefile)
PROGS := boot main title kiosk
HOST := wii_game wii_audio wii_dispatch wii_iso wii_stubs wii_store wii_idle

VIB_DEFS := -DPSX_NO_DEBUG_TOOLS -DPSX_WII=1 -DVIB_SDL_HOST=1 -DVIB_FAST=1 -DPSX_NATIVE_BUILD=1 \
            -DPSX_ENABLE_BLOCK_CYCLES=1 -DPSX_HAS_GAME_DISPATCH=1 -DAPP_DIR='"$(APP_DIR)"' \
            $(if $(EXIT_SECONDS),-DVIB_EXIT_SECONDS=$(EXIT_SECONDS) -DVIB_SCREENSHOTS=1) \
            $(if $(AUTOPLAY),-DVIB_AUTOPLAY=$(AUTOPLAY))
RT_INC   := -Isource -I$(RT)/include -I$(GEN)/main -I$(FW)/recompiler/src -I$(FW)/recompiler/lib/toml11 \
            -include stdint.h -include platform/guest32.h
# The shared Wii sources see the libogc stand-ins; platform/sdl/main.c sees
# them only by name, so they cannot shadow the console SDK.
HOST_INC := -Iplatform/compat -I../source

gen_objs  = $(patsubst $(GEN)/$(1)/%.c,$(OBJ)/gen_$(1)_%.o,$(wildcard $(GEN)/$(1)/*.c))
GEN_OBJS := $(foreach d,$(PROGS),$(OBJ)/prog_$(d).o) $(call gen_objs,bios)
CORE_OBJS = $(addprefix $(OBJ)/rt_,$(addsuffix .o,$(RT_C) $(RT_CXX))) $(GEN_OBJS) \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(HOST))) $(OBJ)/plat_main.o
WRAP := -Wl,--wrap=psx_fatal_halt -Wl,--wrap=psx_crash_trace_dump -Wl,--wrap=psx_idle_note_check
