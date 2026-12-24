# Compile and link rules shared by the SDL builds; include after sources.mk and
# after CC, CXX, CFLAGS, CXXFLAGS and LTO are set.
DISP := psx_dispatch_game_compiled psx_dispatch_game_compiled_checked psx_game_address_in_text \
        psx_game_is_function_entry psx_game_text_native_ok psx_game_text_native_ok_full \
        psx_game_code_ranges_each
ren = $(foreach s,$(DISP),-D$(s)=$(1)_$(s))
GEN_OPT ?= -O2

$(OBJ):
	mkdir -p $(OBJ)

$(OBJ)/rt_%.o: $(RT)/src/%.c | $(OBJ)
	$(CC) $(CFLAGS) $(LTO) $(RT_INC) -c $< -o $@
$(OBJ)/rt_%.o: $(RT)/src/%.cpp | $(OBJ)
	$(CXX) $(CXXFLAGS) $(LTO) $(RT_INC) -c $< -o $@
$(OBJ)/wii_%.o: source/wii_%.c | $(OBJ)
	$(CC) $(CFLAGS) $(LTO) $(HOST_INC) $(RT_INC) -c $< -o $@
$(OBJ)/plat_main.o: platform/sdl/main.c $(INPUT_LIB) | $(OBJ)
	$(CC) $(CFLAGS) -Iplatform/compat -Isource -c $< -o $@

define GENRULE
$(OBJ)/gen_$(1)_%.o: $(GEN)/$(1)/%.c | $(OBJ)
	$$(CC) $$(filter-out -O3,$$(CFLAGS)) $$(GEN_OPT) $(2) $$(RT_INC) -I$(GEN)/$(1) -c $$< -o $$@
endef
$(foreach d,$(PROGS),$(eval $(call GENRULE,$(d),$(call ren,$(d)))))
$(eval $(call GENRULE,bios,))
.SECONDARY: $(foreach d,$(PROGS),$(call gen_objs,$(d)))

# One object per game program with only its renamed dispatch entry points left
# global: GNU binutils on the consoles, Apple ld on the host.
.SECONDEXPANSION:
ifdef PROG_LINK
$(OBJ)/prog_%.o: $$(call gen_objs,$$*)
	$(PREFIX)ld -r $^ -o $@.tmp
	$(PREFIX)objcopy $(foreach s,$(DISP),--keep-global-symbol=$*_$(s)) $@.tmp $@
else
$(OBJ)/prog_%.o: $$(call gen_objs,$$*)
	ld -r $^ $(foreach s,$(DISP),-exported_symbol _$*_$(s)) -o $@
endif
