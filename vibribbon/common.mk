# Sources shared by every platform. Include after setting BUILD.
FW  := $(BUILD_GEN)/psxrecomp
RT  := $(FW)/runtime
GEN := $(BUILD_GEN)/gen

RT_C := memory gpu gpu_sw_renderer gpu_render gpu_vram_dirty dma dma_gpu_ll timers \
        interrupts sio memcard cdrom spu mdec traps psx_cycles psx_icache bios_hle \
        bios_hle_plan psx_bios_backend load_accel color_lut crc32 host_time guest_tty \
        debug_trace_ranges crash_trace event_ring fntrace device_trace parity_trace \
        overlay_capture overlay_loader overlay_path_canon overlay_backend autocompile \
        code_provider data_shards starvation_ring latency_ring savestate \
        savestate_admission psx_rewind psx_selfcheck dirty_ram_interp \
        card_read_summary card_data_writes audio_shadow audio_trace \
        spu_shadow ws_ui_group ws_aspect_cone_math game_options controller_policy \
        controller_port_route frame_pacing frame_interpolation netplay_snap_ring \
        psx_stick freeze_dump_policy freeze_heartbeat cosim cosim_state mod_builtin_speed boot_state
RT_CXX := gte pgxp mod_runtime mod_packages text_xlate cue_sheet disc_path disc_identity

COMMON_DEFS := -DPSX_NATIVE_BUILD=1 -DPSX_ENABLE_BLOCK_CYCLES=1 -DPSX_HAS_GAME_DISPATCH=1 -DPSX_NO_DEBUG_TOOLS -DPSX_CONSOLE=1 $(if $(EXIT_SECONDS),-DVIB_EXIT_SECONDS=$(EXIT_SECONDS))
COMMON_INC  := -Icommon -I$(RT)/include -I$(GEN)/main -I$(FW)/recompiler/src -I$(FW)/recompiler/lib/toml11

GEN_OBJS = $(foreach d,boot main bios,\
             $(patsubst $(GEN)/$(d)/%.c,$(OBJ)/gen_$(d)_%.o,$(wildcard $(GEN)/$(d)/*.c)))
CORE_OBJS = $(addprefix $(OBJ)/rt_,$(addsuffix .o,$(RT_C) $(RT_CXX))) $(GEN_OBJS) \
            $(patsubst common/%.c,$(OBJ)/common_%.o,$(wildcard common/*.c))

# boot / main / bios each include their own decls header. The two game programs
# export identical dispatch entry points, so each gets its own prefix (combined
# again in common/dispatch.c).
DISP := psx_dispatch_game_compiled psx_game_address_in_text psx_game_is_function_entry \
        psx_game_text_native_ok psx_game_text_native_ok_full
ren = $(foreach s,$(DISP),-D$(s)=$(1)_$(s))

define CORE_RULES
$$(OBJ):
	mkdir -p $$(OBJ)
$$(OBJ)/rt_%.o: $$(RT)/src/%.c | $$(OBJ)
	$$(CC) $$(CFLAGS) -c $$< -o $$@
$$(OBJ)/rt_%.o: $$(RT)/src/%.cpp | $$(OBJ)
	$$(CXX) $$(CXXFLAGS) -c $$< -o $$@
$$(OBJ)/common_%.o: common/%.c | $$(OBJ)
	$$(CC) $$(CFLAGS) -c $$< -o $$@
$$(OBJ)/gen_boot_%.o: $$(GEN)/boot/%.c | $$(OBJ)
	$$(CC) $$(CFLAGS) $$(call ren,boot) -I$$(GEN)/boot -c $$< -o $$@
$$(OBJ)/gen_main_%.o: $$(GEN)/main/%.c | $$(OBJ)
	$$(CC) $$(CFLAGS) $$(call ren,main) -I$$(GEN)/main -c $$< -o $$@
$$(OBJ)/gen_bios_%.o: $$(GEN)/bios/%.c | $$(OBJ)
	$$(CC) $$(CFLAGS) -I$$(GEN)/bios -c $$< -o $$@
endef
