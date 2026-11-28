# GLTron for AmigaOS -- GLTron 0.70 as a minigl.library 29.1 client.
#
#   gmake            dist/GLTron: the program + data, scripts, art, music
#   gmake clean      build/ and dist/
#
# GCC only (m68k-amigaos-gcc, libnix): a third-party port, like GLQuake for
# R200. Every gl call goes through minigl.library's ABI-5 dispatch table
# (the 29.1 client SDK), so the one binary runs on RadeonGL (Radeon 9200 /
# R200 via openpci + P96) and on PiStorm3D (Emu68's VideoCore).
#
# The upstream autotools files (configure, Makefile.am/.in) are left as
# they were; this Makefile replaces them for the Amiga build.
#
# amiga/ holds the platform layer that replaces SDL: system_amiga.c (main
# loop, clock, keys, mouse), video_amiga.c (MiniGL context), joy_amiga.c
# (lowlevel.library), directory_amiga.c, init_amiga.c, audio_amiga.c, the
# stack and exit handling in main_amiga.c, and amiga/include/ = shim
# headers named SDL.h / SDL_opengl.h so GLTron's portable code compiles as
# it is.

CROSS    ?= $(HOME)/amiga-arm/bin/m68k-amigaos-
CC       := $(CROSS)gcc
OBJDUMP  := $(CROSS)objdump
PYTHON   ?= python3

# the minigl.library 29.1 client SDK (RadeonGL's copy, not part of this
# repository)
MGL_SDK  ?= ../RadeonGL/sdk/minigl-29.1
RGL_TOOLS ?= ../RadeonGL/tools
# AHI's developer headers (RadeonGL's copy)
AHI_INC  ?= ../RadeonGL/sdk/ahi/include

# 68060 code with the FPU: runs on a 68060, on Emu68 (which reports a 68040
# and implements the 6888x instructions itself) and on a 68020/030 with an
# FPU; main_amiga.c refuses a machine without one.
CPUFLAGS := -m68060 -m68881

# a variant: gmake glcheck (OBJDIR=build/glcheck, EXTRA_DEFS=-DGLTRON_GLCHECK)
OBJDIR   ?= build
EXTRA_DEFS ?=
DEFS     := $(EXTRA_DEFS) -DGLTRON_AMIGA -DSEPARATOR="'/'" -DPREF_DIR=\"PROGDIR:\" \
            -DSNAP_DIR=\"PROGDIR:\" -DVERSION=\"0.70\" -DPACKAGE=\"gltron\"
INCS     := -Iamiga/include -Iamiga -Isrc/include -Ilua/include -Inebu/include \
            -I$(MGL_SDK)/minigl-shared-library/include -I$(AHI_INC) \
            -include amiga/include/amiga_port.h
WARN     := -Wall -Wno-pointer-sign -Wno-unused-variable -Wno-unused-but-set-variable \
            -Werror=implicit-function-declaration
OPT      := -O2 -fno-strict-aliasing
CFLAGS   := -std=gnu99 -noixemul $(CPUFLAGS) $(OPT) $(WARN) $(DEFS) $(INCS)
LDFLAGS  := -noixemul $(CPUFLAGS)
LIBS     := -L$(MGL_SDK)/lib -lminigl -lm -lamiga

LUA_SRC  := $(addprefix lua/src/,lapi.c lcode.c ldebug.c ldo.c lfunc.c lgc.c llex.c \
              lmem.c lobject.c lparser.c lstate.c lstring.c ltable.c ltests.c ltm.c \
              lundump.c lvm.c lzio.c) \
            $(addprefix lua/src/lib/,lauxlib.c lbaselib.c ldblib.c liolib.c lmathlib.c \
              lstrlib.c)

NEBU_SRC := $(addprefix nebu/base/,geom.c vector.c matrix.c random.c util.c) \
            $(addprefix nebu/filesystem/,filesystem.c file_io.c) \
            nebu/input/system_keynames.c \
            nebu/scripting/scripting.c \
            $(addprefix nebu/video/,console.c pixels.c png_texture.c)

GAME_SRC := src/gltron.c \
            src/audio/sound.c \
            src/base/util.c \
            src/configuration/settings.c \
            $(addprefix src/filesystem/,path.c dirsetup.c) \
            $(addprefix src/game/,camera.c computer.c computer_utilities.c credits.c \
              engine.c event.c game.c globals.c gui.c init.c menu.c pause.c timedemo.c \
              switchCallbacks.c scripting_interface.c) \
            src/input/input.c \
            $(addprefix src/video/,artpack.c explosion.c fonts.c fonttex.c gamegraphics.c \
              graphics_fx.c graphics_hud.c graphics_lights.c graphics_utility.c \
              graphics_world.c load_texture.c material.c model.c recognizer.c \
              screenshot.c skybox.c texture.c trail.c trail_geometry.c trail_render.c \
              video.c visuals_2d.c loadscreen.c)

AMIGA_SRC := $(addprefix amiga/,main_amiga.c system_amiga.c video_amiga.c joy_amiga.c \
              directory_amiga.c init_amiga.c audio_amiga.c snd_paula.c stb_image_impl.c \
              prof_amiga.c panflip_amiga.c libgcc64.c)

# Frank Wille's Paula audio interrupt (from Amiga GLQuake, unchanged)
AMIGA_ASM := amiga/snd_int68k_gas.s

# libxmp-lite 4.7.4 (MIT licence: amiga/thirdparty/libxmp-lite/README): the
# music, an Impulse Tracker module, mixed by amiga/audio_amiga.c
XMP_DIR  := amiga/thirdparty/libxmp-lite
XMP_SRC  := $(wildcard $(XMP_DIR)/src/*.c) $(wildcard $(XMP_DIR)/src/loaders/*.c)
XMP_DEFS := -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC -DLIBXMP_NO_DEPACKERS
SRCS     := $(LUA_SRC) $(NEBU_SRC) $(GAME_SRC) $(AMIGA_SRC) $(XMP_SRC)
# RadeonGL's PC sampler (GLTronProfile=<file>, amiga/prof_amiga.c)
RGL_DIR  ?= ../RadeonGL
# cybergraphics.library's headers (RadeonGL's copy): the own present's pixel
# format (amiga/panflip_amiga.c, Doom 64's)
$(OBJDIR)/amiga/panflip_amiga.o: CFLAGS += -I$(RGL_DIR)/sdk/cgx/include
PCPROF_O := $(OBJDIR)/rgl/pcprof.o
OBJS     := $(addprefix $(OBJDIR)/,$(SRCS:.c=.o) $(AMIGA_ASM:.s=.o)) $(PCPROF_O)
DEPS     := $(OBJS:.o=.d)

OUT      := dist/GLTron
EXE      ?= $(OUT)/GLTron

.PHONY: all clean data glcheck expdump
all: $(EXE) data

# GLTronCheck: every state call followed by glGetError, the first error at
# each source line printed with its call and argument (gl_compat.h)
glcheck:
	$(MAKE) OBJDIR=build/glcheck EXTRA_DEFS=-DGLTRON_GLCHECK EXE=$(OUT)/GLTronCheck $(OUT)/GLTronCheck

# GLTronDump: every explosion's view test written to DEV:Test/expdump.bin
# (model.c, GLTRON_EXP_DUMP) for tools/exp_cull.py
expdump:
	$(MAKE) OBJDIR=build/expdump EXTRA_DEFS=-DGLTRON_EXP_DUMP EXE=$(OUT)/GLTronDump $(OUT)/GLTronDump

# src/gltron.c's main() runs on main_amiga.c's own stack
$(OBJDIR)/src/gltron.o: CFLAGS += -Dmain=gltron_main

$(PCPROF_O): $(RGL_DIR)/glsmoke/pcprof.c $(RGL_DIR)/glsmoke/pcprof.h
	@mkdir -p $(dir $@)
	$(CC) -std=gnu99 -noixemul $(CPUFLAGS) -O2 -Wall -Wno-pointer-sign -c -o $@ $<

$(OBJDIR)/amiga/prof_amiga.o: CFLAGS += -I$(RGL_DIR)/glsmoke

# libxmp-lite with its own flags (not GLTron's port header and defines)
$(addprefix $(OBJDIR)/,$(XMP_SRC:.c=.o)): CFLAGS := -std=gnu99 -noixemul $(CPUFLAGS) \
	-O2 -fno-strict-aliasing -Wall -Wno-pointer-sign $(XMP_DEFS) -I$(XMP_DIR)/include \
	-I$(XMP_DIR)/src
$(OBJDIR)/amiga/audio_amiga.o: CFLAGS += $(XMP_DEFS) -I$(XMP_DIR)/include

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(CPUFLAGS) -c -o $@ $<

$(EXE): $(OBJS)
	@mkdir -p $(OUT)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBS) -Wl,-Map=$(OBJDIR)/GLTron.map
	@if [ -f "$(RGL_TOOLS)/check_fpu060.py" ]; then \
	    GCC_OBJDUMP=$(OBJDUMP) $(PYTHON) -I $(RGL_TOOLS)/check_fpu060.py $@; fi

# the game's files, beside the program (src/filesystem/path.c: PROGDIR:)
DATA_FILES  := $(wildcard data/*.obj data/*.mtl data/*.wav data/*.ftx data/*.txt data/*.fbmp)
ART_FILES   := $(wildcard art/default/*.png art/default/*.lua)
SCRIPT_FILES := $(wildcard scripts/*.lua)
MUSIC_FILES := $(wildcard music/*.it)

data: $(EXE)
	@mkdir -p $(OUT)/data $(OUT)/art/default $(OUT)/scripts $(OUT)/music
	cp -X $(DATA_FILES) $(OUT)/data/
	cp -X $(ART_FILES) $(OUT)/art/default/
	cp -X $(SCRIPT_FILES) $(OUT)/scripts/
	cp -X $(MUSIC_FILES) $(OUT)/music/

clean:
	rm -rf build dist

-include $(DEPS)

# --- FS-UAE autotest (RadeonGL's harness, GLTron's own copy) ---------------
# gmake autotest T=<name in test/auto>: boots fsuae/local/autotest-System-040.hdf
# (a copy of RadeonGL's autotest disk; its S:User-Startup runs DEV:Test/AutoRun),
# DEV: = dist/. Serial port 1242 (RadeonGL uses 1240). Before a run: FS-UAE
# must be free (pgrep -x fs-uae absent for 90 s) and the MiniGL session told.
KICKSTART_FILE ?= $(HOME)/Developer/AmigaEmu/ROMs/kick32.rom
AUTOTEST_CONFIG := fsuae/local/GLTron-autotest-040.fs-uae

$(AUTOTEST_CONFIG): fsuae/autotest-040.fs-uae.in
	mkdir -p fsuae/local
	sed -e 's|@KICKSTART_FILE@|$(KICKSTART_FILE)|g' -e 's|@PROJECT_PATH@|$(CURDIR)|g' \
	    -e 's|@PROJECT_DIST@|$(CURDIR)/dist|g' -e 's|@PROJECT_NAME@|GLTron|g' $< > $@

.PHONY: autotest
autotest: all $(AUTOTEST_CONFIG)
	@test -n "$(T)" || { echo "usage: gmake autotest T=<name in test/auto>"; exit 2; }
	@test -f fsuae/local/autotest-System-040.hdf || { echo "no fsuae/local/autotest-System-040.hdf (copy RadeonGL's)"; exit 2; }
	@test -f dist/Libs/RadeonGL/minigl.library || { echo "no dist/Libs/RadeonGL/minigl.library (RadeonGL 0.11)"; exit 2; }
	@mkdir -p dist/Test
	cp test/auto/RunTimedemo test/auto/RunTimedemoExe test/auto/RunTimedemoSnd test/auto/RunCensus test/auto/WaitDone test/auto/InstallClicks test/auto/InstallClicksAverage test/auto/RunTimedemoLib test/auto/RunMenuExe test/auto/RunMenuRestart test/auto/RunTimedemoMus dist/Test/
	@for t in Grab InputPoke; do test -f dist/Test/$$t || cp ../RadeonGL/dist/Test/$$t dist/Test/; done
	tools/autotest.sh $(AUTOTEST_CONFIG) $(T)

# --- the binary release (tools/make_release.sh) -------------------------------
# release-stage: the package drawer as dist/Release/GLTron (DEV:Release/GLTron
# in FS-UAE: gmake autotest T=GLTronInstallRun); release-dist: release/GLTron.lha
# and release/GLTron.readme from the COMMITTED tree. The version is set by hand
# in amiga/include/gltron_version.h (no bumprev here).
.PHONY: release-stage release-dist release-test
release-stage:
	sh tools/make_release.sh --stage
release-dist:
	sh tools/make_release.sh
release-test:
	sh tools/make_release.sh --test-archive

# --- test programs (dist/Test) ------------------------------------------------
# LitColor: lit geometry's colour, the ways GLTron asks for it (two-sided
# lighting, GL_FRONT materials, colour material from a ubyte array, DECAL)
LITCOLOR := dist/Test/LitColor

$(LITCOLOR): test/amiga/litcolor.c
	@mkdir -p dist/Test
	$(CC) -std=gnu99 -noixemul $(CPUFLAGS) -O2 -Wall -Wno-pointer-sign \
	    -I$(MGL_SDK)/minigl-shared-library/include -Iamiga/include -o $@ $< \
	    -L$(MGL_SDK)/lib -lminigl -lm -lamiga

.PHONY: tests
tests: $(LITCOLOR)
