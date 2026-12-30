# CorsixTH for AmigaOS 3.x (AGA): a 68060 with FPU, or with NOFPU=1 any 68020 or better without one.
# HEADLESS=1 makes a headless PC build for measuring.
# The Amiga program is optimised as a whole, by counts (profile/) taken in a busy hospital and in a session with the film,
# the menu, music, clicks, scrolling, saving and loading (profile/drive.lua). Whatever is not in them gets slow. To take them again:
#   make NOFPU=1 RECORD=AMIGATEST:out/	then play it on the Amiga, leave the game, and copy the .gcda files into profile/
# DEPS holds lua-5.4.8, lpeg-1.1.0 and luafilesystem-1_8_0, unpacked; FT_INC has FreeType's headers.
DEPS ?= ../../deps
LUA := $(DEPS)/lua-5.4.8/src
S := ../CorsixTH/Src
O := build-$(if $(HEADLESS),pc,amiga$(if $(NOFPU),-nofpu))
ifdef HEADLESS
CC := gcc
CXX := g++
CPU := -DLUA_USE_POSIX -DSHIM_CHECK
SHIM := sdl_pc.cpp
else
PREFIX ?= m68k-amigaos-
CC := $(PREFIX)gcc
CXX := $(PREFIX)g++
CPU := $(if $(NOFPU),-m68020-60 -msoft-float,-m68060 -m68881)
SHIM := sdl_amiga.cpp
PLAT := plat_amiga.c plat_sound.c amiga_c2p8.c amiga_c2p8_68k.S
# The counts are found by the number of a function and the name of its source file, so keep DEPS relative.
XF := --param=profile-func-internal-id=1 $(if $(RECORD),-fprofile-generate -fprofile-update=single -DPROFILE_TO='"$(RECORD)"',-flto -fprofile-use -fprofile-correction)
LDFLAGS := -Wl,--wrap=opendir,--wrap=stat,--wrap=lstat,--wrap=mkdir,--wrap=open,--wrap=fopen
endif
INC := -I. -I$(S) -I../libs/rnc -I$(LUA) $(if $(FT_INC),-idirafter $(FT_INC))
CXXSRC := $(filter-out $(S)/fluid_player.cpp $(S)/midi_player.cpp $(S)/th_lua_midi.cpp $(S)/th_movie.cpp,$(wildcard $(S)/*.cpp)) \
	../CorsixTH/SrcUnshared/main.cpp ../libs/rnc/rnc.cpp soft.cpp smacker.cpp movie.cpp sound.cpp music.cpp glue.cpp $(SHIM)
CSRC := $(filter-out $(LUA)/lua.c $(LUA)/luac.c,$(wildcard $(LUA)/*.c)) $(wildcard $(DEPS)/lpeg-1.1.0/*.c) \
	$(DEPS)/luafilesystem-1_8_0/src/lfs.c $(S)/random.c $(PLAT)
OBJ := $(patsubst %,$(O)/%.o,$(subst /,_,$(subst ../,,$(subst $(DEPS)/,,$(CXXSRC) $(CSRC)))))

$(O)/CorsixTH: $(OBJ)
	$(CXX) $(CPU) $(XF) $(LDFLAGS) -o $@ $(OBJ) -lz -lm
define cxxrule
$(O)/$(subst /,_,$(subst ../,,$(subst $(DEPS)/,,$(1)))).o: $(1) $(wildcard *.h SDL3/*.h SDL3_mixer/*.h $(S)/*.h) | $(O)
	$(CXX) -std=c++17 $(CPU) -O2 $(XF) -w -fpermissive -include compat.h $(INC) -c $$< -o $$@
endef
define crule
$(O)/$(subst /,_,$(subst ../,,$(subst $(DEPS)/,,$(1)))).o: $(1) | $(O)
	$(CC) $(CPU) -O2 $(XF) -w $(INC) -c $$< -o $$@
endef
$(foreach f,$(CXXSRC),$(eval $(call cxxrule,$(f))))
$(foreach f,$(CSRC),$(eval $(call crule,$(f))))
$(O):
	mkdir -p $(O)
	$(if $(HEADLESS)$(RECORD),,cp profile/*.gcda $(O)/)
clean:
	rm -rf build-pc build-amiga build-amiga-nofpu
.PHONY: clean
