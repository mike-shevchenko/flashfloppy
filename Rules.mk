TOOL_PREFIX = arm-none-eabi-
CC = $(TOOL_PREFIX)gcc
OBJCOPY = $(TOOL_PREFIX)objcopy
LD = $(TOOL_PREFIX)ld

ifneq ($(VERBOSE),1)
TOOL_PREFIX := @$(TOOL_PREFIX)
endif

FLAGS := -g -Os -nostdlib -std=gnu99 -iquote $(ROOT)/inc
FLAGS += -Wall -Werror -Wno-format -Wdeclaration-after-statement
FLAGS += -Wstrict-prototypes -Wredundant-decls -Wnested-externs
FLAGS += -fno-common -fno-exceptions -fno-strict-aliasing
FLAGS += -mlittle-endian -mthumb -mfloat-abi=soft
FLAGS += -Wno-unused-value -ffunction-sections
FLAGS += -Wundef

## STM32F105
ifeq ($(mcu),stm32f105)
# Its images are nearly full: flags that make GCC emit less code than
# -Os alone, each measured, at a little speed in loops.
FLAGS += -fno-schedule-insns2 -fno-move-loop-invariants
FLAGS += -fmerge-all-constants -fno-ipa-sra -fno-caller-saves
FLAGS += -fno-partial-inlining -fno-inline-small-functions

FLAGS += -mcpu=cortex-m3

# Build hack for an Apple2-specific bootloader which knows that QFN32 pin
# PA10 is reassigned.
ifeq ($(target),apple2-bootloader)
override target=bootloader
FLAGS += -DAPPLE2_BOOTLOADER=1
else ifeq ($(target),apple2-bl_update)
override target=bl_update
FLAGS += -DAPPLE2_BOOTLOADER=1
endif

ifeq ($(target),bootloader)
# Debug bootloader doesn't fit in 32kB
override level=prod
endif

# Multi is the fullest target: optimize it across files at link time,
# inlining no small function that is not called once or declared inline.
ifeq ($(target),multi)
FLAGS += -flto -fno-inline-small-functions
# A call not inlined hides its effects on memory from the caller, as it
# does without LTO.
FLAGS += -fno-ipa-reference -fno-ipa-pure-const
# TODO: Add -fno-ipa-modref once the toolchain is GCC 11 or later.
endif

## AT32F435
else ifeq ($(mcu),at32f435)
FLAGS += -mcpu=cortex-m4
endif

MCU_FLAG := -DMCU=MCU_$(mcu)
$(mcu) := y

TARGET_FLAG := -DTARGET=TARGET_$(target)
$(target) := y

LEVEL_FLAG := -DLEVEL=LEVEL_$(level)
$(level) := y

FLAGS += $(MCU_FLAG) $(TARGET_FLAG) $(LEVEL_FLAG)

# On-device diagnostics omit LFN; host tools retain it for development.
ifneq ($(filter $(level),debug logfile),)
FLAGS += -DDIAGNOSTIC_BUILD=1
endif

# fw307=y|n overrides the default support of the Apple2 phases' wiring of
# Gotek firmware 307 (APPLE2_FW307 in src/gotek/floppy.c).
ifneq ($(fw307),)
FLAGS += -DAPPLE2_FW307=$(if $(filter y,$(fw307)),1,0)
endif

# minimal_ui=y: the logfile and debug builds for STM32F105 and
# AT32F415 don't have enough flash memory for future features, so this
# option leaves fancy UI features out of those builds via -DMINIMAL_UI=1.
ifeq ($(mcu),stm32f105)
minimal_ui ?= $(debug)$(logfile)
endif
ifeq ($(minimal_ui),y)
FLAGS += -DMINIMAL_UI=1
endif

FLAGS += -MMD -MP
DEPS = *.d

FLAGS += $(FLAGS-y)

CFLAGS := $(CFLAGS-y) $(FLAGS) $(EXTRA_CFLAGS) -include decls.h
AFLAGS := $(AFLAGS-y) $(FLAGS) -include build_enums.h -D__ASSEMBLY__
LDFLAGS := $(LDFLAGS-y) $(FLAGS) -Wl,--gc-sections

# Reduce space wasted on alignment padding between sections.
LDFLAGS += -Wl,--sort-section=alignment

SRCDIR := $(shell $(PYTHON) $(ROOT)/scripts/srcdir.py $(CURDIR) $(ROOT))
include $(SRCDIR)/Makefile

SUBDIRS += $(SUBDIRS-y)
OBJS += $(OBJS-y) $(OBJS-^n) $(patsubst %,%/build.o,$(SUBDIRS))

# Force execution of pattern rules (for which PHONY cannot be directly used).
.PHONY: FORCE
FORCE:

.PHONY: clean

.SECONDARY:

build.o: $(OBJS)
	$(LD) -r -o $@ $^

%/build.o: FORCE
	+mkdir -p $*
	$(MAKE) -f $(ROOT)/Rules.mk -C $* build.o

%.ld: $(SRCDIR)/%.ld.S $(SRCDIR)/Makefile
	@echo CPP $@
	$(CC) -P -E $(AFLAGS) $< -o $@

# The asm of a naked function hides what it calls and touches from the
# compiler, which must be told to assume nothing of it by noipa.
%.elf: $(OBJS) %.ld $(SRCDIR)/Makefile
	@echo LD $@
	@if grep -rnE '[(,] *naked *[),]' --include='*.[ch]' $(ROOT)/src \
	    $(ROOT)/inc | grep -v noipa; then \
	    echo "Naked function without noipa" >&2; false; fi
	$(CC) $(LDFLAGS) -T$(*F).ld $(OBJS) -o $@
	chmod a-x $@

%.hex: %.elf
	@echo OBJCOPY $@
	$(OBJCOPY) -O ihex $< $@
	chmod a-x $@
	$(PYTHON) $(ROOT)/scripts/check_hex.py $@ $(mcu)
ifneq ($(target),bootloader)
	srec_cat ../bootloader/target.hex -Intel $@ -Intel -o $@ -Intel
endif

%.bin: %.elf
	@echo OBJCOPY $@
	$(OBJCOPY) -O binary $< $@
	chmod a-x $@

%.dfu: %.hex
	$(PYTHON) $(ROOT)/scripts/dfu-convert.py -i $< $@

%.o: $(SRCDIR)/%.c $(SRCDIR)/Makefile
	@echo CC $@
	$(CC) $(CFLAGS) -c $< -o $@

%.o: $(SRCDIR)/%.S $(SRCDIR)/Makefile
	@echo AS $@
	$(CC) $(AFLAGS) -c $< -o $@

-include $(DEPS)
