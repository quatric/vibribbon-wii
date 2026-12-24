# Vib-Ribbon, statically recompiled, for Wii, Wii U and Switch.
#
#   scripts/gen.sh "<Track 1.bin>"   # once, generates build/gen from your disc
#   make wii | wiiu | switch | host
EXIT_SECONDS ?=
export EXIT_SECONDS

.PHONY: all wii wiiu switch host clean
all: wii wiiu switch
wii wiiu switch host:
	$(MAKE) -f platform/$@/Makefile
clean:
	rm -rf build/obj-* build/wii build/wiiu build/switch
