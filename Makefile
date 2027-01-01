# Start every build here, from the repository root:
#   mingw32-make                       asks for your copy of the game
#   mingw32-make GAME="D:\OREGON.EXE"  builds that edition and compares the result
#   mingw32-make identify              names the edition and its tools, builds nothing
#   mingw32-make TARGET=win32          builds one platform without questions
SHELL := cmd.exe
.SHELLFLAGS := /d /s /c
.DEFAULT_GOAL := build
.PHONY: build identify period prepare all resources
include tools/period/settings.mk

ifneq ($(findstring $$,$(value GAME)),)
$(error Use a path without dollar signs)
endif

# GAME, or a build without a TARGET, goes to the guide. It recognizes the file
# by its contents, looks for the tools and runs tools/period/MAKEFILE.
# Only settings with a value are passed on, so the others keep their defaults.
settings := VC4 VC4_CRT BC31_BIN BC31_IDE BC31_INCLUDE BC31_LIB BC5_BIN BC5_INCLUDE
settings += DOS_KIT DOSCALLS_KIT DOS_GX_KIT DOS_TASM DOS_TLIB DOS_MASM DOS_C_COMPARE
settings += MPW_KIT MPW_LIBS MPW_CONTROLS MPW_LINK_KIT MAC10_HFS MAC10_COLOR
settings += EMULATED DOSBOX HOST_CC GIT_BASH
build identify: export OT_FILE := $(GAME)
build identify: export OT_MAKE := $(MAKE)
ifneq ($(and $(strip $(TARGET)),$(if $(strip $(GAME)),,1)),)
build: period
else
export $(foreach name,$(settings),$(if $(strip $($(name))),$(name)))
build:
	@tools\period\guide.cmd
endif
identify:
	@tools\period\guide.cmd identify

period:
	+@$(MAKE) -f tools/period/MAKEFILE

# DOS can compile the game without the third-party libraries needed to link.
.PHONY: objects link genus
objects link genus:
	+@$(MAKE) -f tools/period/MAKEFILE $@

prepare:
	+@$(MAKE) -f tools/period/MAKEFILE PREPARE_ONLY=1

resources all:
	+@$(MAKE) -f tools/period/MAKEFILE TARGET=$@
