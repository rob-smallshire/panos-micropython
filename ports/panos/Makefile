# MicroPython for Acorn Panos on the NS32016, compiled with PCC.
#
#   make                    objects for Panos, in build-panos-minimal, with the cross-compiler panos-pcc
#   make TARGET=host        the same configuration for this computer, in build-host-minimal: the reference
#   make VARIANT=core ...   a larger configuration, from variants/core, in build-panos-core and so on
#   make TARGET=host SANITIZE=1   ... with the address and undefined-behaviour sanitizers
#
# Objects for Panos can't be linked here: only Acorn's linker can, on Panos (see tools/panos-test.py).

TOP := ../../micropython
include $(TOP)/py/mkenv.mk

TARGET ?= panos
VARIANT ?= minimal
BUILD = build-$(TARGET)-$(VARIANT)$(if $(filter 1,$(SANITIZE)),-sanitize)$(if $(BEEB_HOST_DIRPATH),-sprites)

QSTR_DEFS = qstrdefsport.h
QSTR_GLOBAL_DEPENDENCIES += variants/$(VARIANT)/mpconfigvariant.h
MICROPY_ROM_TEXT_COMPRESSION ?= 0

include $(TOP)/py/py.mk
include $(TOP)/extmod/extmod.mk

PORT_DIRPATH := $(abspath .)
TOOLS_DIRPATH := $(abspath ../../tools)

INC += -Ivariants/$(VARIANT)
INC += -I.
INC += -I$(TOP)
INC += -I$(BUILD)

# A variant's own make settings, such as PANOS_CFLAGS
-include variants/$(VARIANT)/mpconfigvariant.mk

# beeb.sprites's headers, when BEEB_HOST_DIRPATH names a copy of panos-beeb-host (see below)
ifneq ($(BEEB_HOST_DIRPATH),)
ifeq ($(TARGET),panos)
INC += -I$(BEEB_HOST_DIRPATH)/include -I$(BEEB_HOST_DIRPATH)/src
CFLAGS_EXTRA += -DMICROPY_PY_BEEB_SPRITES=1
endif
endif

ifeq ($(TARGET),panos)
# Variables stay in registers across calls, about 7% faster and 4% smaller. Every file must have it, and gc_collect
# (main.c) saves the registers that Acorn's setjmp doesn't, for the collector to see.
PANOS_CFLAGS += --keep-registers
CC = $(TOOLS_DIRPATH)/pcc-cc
CPP = $(CC) -E $(PANOS_CFLAGS)
CFLAGS += $(INC) $(PANOS_CFLAGS) $(CFLAGS_EXTRA)
else ifeq ($(TARGET),host)
CC = cc
LD = $(CC)
# Plain char is unsigned on Panos, so it is on the host too.
CFLAGS += $(INC) -Wall -Werror -std=c99 -funsigned-char -g -Os $(CFLAGS_EXTRA)
ifeq ($(SANITIZE),1)
# As MicroPython's CI has them (tools/ci.sh), and without clang's pointer-overflow check, which upstream's code trips
# harmlessly (a zero offset added to a null pointer, in py/bc.c).
SANITIZERS = -fsanitize=address,undefined -fno-sanitize=nonnull-attribute,pointer-overflow \
	-fsanitize-address-use-after-return=never -fsanitize-ignorelist=$(PORT_DIRPATH)/sanitize-ignore.txt
CFLAGS += $(SANITIZERS) -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DMP_ASAN=1 -DMP_UBSAN=1
LDFLAGS += $(SANITIZERS)
endif
else
$(error TARGET must be panos or host)
endif

SRC_C = \
	main.c \
	file.c \
	panos_os.c \
	modbeeb.c \
	hal.c \
	shared/readline/readline.c \
	shared/runtime/gchelper_generic.c \
	shared/runtime/pyexec.c \
	shared/runtime/stdout_helpers.c \
	shared/runtime/sys_stdio_mphal.c \

SRC_QSTR += main.c file.c panos_os.c modbeeb.c shared/readline/readline.c shared/runtime/pyexec.c shared/runtime/sys_stdio_mphal.c

# beeb.sprites, from panos-beeb-host, when BEEB_HOST_DIRPATH names a copy of it: sprites drawn by the host's 6502
ifneq ($(BEEB_HOST_DIRPATH),)
ifeq ($(TARGET),panos)
SRC_C += modbeebsprites.c beebhost.c beebsprites.c core_code.c survey_code.c sprites_code.c vsync_code.c
SRC_QSTR += modbeebsprites.c
vpath %.c $(BEEB_HOST_DIRPATH)/src
endif
endif

# The core, and extmod's modules, which compile to almost nothing unless the variant turns them on
OBJ += $(PY_O)
OBJ += $(addprefix $(BUILD)/, $(SRC_C:.c=.o))

ifeq ($(TARGET),panos)
all: $(BUILD)/objects.txt
else
all: $(BUILD)/micropython
endif

# The objects for Panos, one per line, for the step that links them on Panos.
$(BUILD)/objects.txt: $(OBJ)
	$(ECHO) "LIST $@"
	$(Q)printf '%s\n' $(OBJ) > $@

$(BUILD)/micropython: $(OBJ)
	$(ECHO) "LINK $@"
	$(Q)$(LD) $(LDFLAGS) -o $@ $^ $(LIBS)

include $(TOP)/py/mkrules.mk
