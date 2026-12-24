# Headless desktop build of the shared core (the test host).
#   make -f platform/host/Makefile EXIT_SECONDS=30
BUILD_GEN := build
OBJ := build/obj-host$(if $(EXIT_SECONDS),-exit$(EXIT_SECONDS))
include common.mk

CC  ?= cc
CXX ?= c++
CFLAGS   := -O2 -g $(COMMON_DEFS) $(COMMON_INC) -Iplatform/host -ffunction-sections -fdata-sections -w
CXXFLAGS := $(CFLAGS) -std=gnu++17

vibribbon-host: $(CORE_OBJS) $(OBJ)/plat_main.o
	$(CXX) $^ -Wl,-dead_strip -lpthread -lz -lm -o $(OBJ)/$@

$(eval $(CORE_RULES))
$(OBJ)/plat_%.o: platform/host/%.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
.DEFAULT_GOAL := vibribbon-host
