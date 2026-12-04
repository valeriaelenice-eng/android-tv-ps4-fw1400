TOOLCHAIN_PREFIX ?=
CC = $(TOOLCHAIN_PREFIX)gcc
AR = $(TOOLCHAIN_PREFIX)ar
OBJCOPY = $(TOOLCHAIN_PREFIX)objcopy

FW_DEFINE ?=
EXTRA_CFLAGS ?=
BUILD_DIR ?= .

ifeq ($(strip $(FW_DEFINE)),)
$(error FW_DEFINE must be set, e.g. FW_DEFINE=PS4_7_00)
endif

# GNU make cannot safely handle spaces in BUILD_DIR: pattern rules break
# ("mixed implicit and normal rules") and unquoted paths split, which once
# made a build try to rm a fragment of a Windows path. Fail fast with a
# clear message instead of a confusing error. Workaround: use a path
# without spaces, e.g. BUILD_DIR=/tmp/kexec-build.
# Real support for spaces in BUILD_DIR is PENDING (GNU make limitation,
# not fixed here): no .SECONDEXPANSION or quoting workaround was attempted.
empty :=
space := $(empty) $(empty)
ifneq ($(findstring $(space),$(BUILD_DIR)),)
$(error BUILD_DIR must not contain spaces (GNU make limitation); use a path without spaces, e.g. BUILD_DIR=/tmp/kexec-build)
endif

CFLAGS=$(CFLAG) -D$(FW_DEFINE) $(EXTRA_CFLAGS) -DKASLR -DNO_SYMTAB -DDO_NOT_REMAP_RWX
CFLAGS += -march=btver2 -masm=intel -std=gnu11 -ffreestanding -fno-common \
	-fPIE -fno-stack-protector -fomit-frame-pointer -nostdlib -nostdinc \
	-fno-asynchronous-unwind-tables \
	-Os -Wall -Werror \
	-mcmodel=small -mno-red-zone

# Linker flags live here, NOT in CFLAGS: CFLAGS is also used for -c
# compiles, and Clang with -Werror rejects unused -Wl,... arguments on
# a compile-only step (exit 2). Only the kexec.elf link rule uses
# $(LDFLAGS), so -z,noexecstack is still applied at link time.
# -pie is a link-driver flag too: Clang with -Werror rejects it on a
# compile-only step, exactly like the -Wl,... flags above. -fPIE stays
# in CFLAGS (it is the compile-side flag).
LDFLAGS=-pie -Wl,--no-dynamic-linker,--build-id=none,-T,kexec.ld,--nmagic,-z,noexecstack

SOURCES := kernel.c kexec.c linux_boot.c linux_thunk.S uart.c firmware.c \
	acpi.c crc32.c x86_patch.c memcpy.c kexec_alloc.c kernel_hook_rip_collector.c kernel_hook_rip_capture.c kernel_hook_rendezvous_patch.c kernel_hook_rip_capture_entry.S kernel_hook_rendezvous_patch_entry.S

OBJS := $(addprefix $(BUILD_DIR)/,$(patsubst %.S,%.o,$(patsubst %.c,%.o,$(SOURCES))))

all: $(BUILD_DIR)/libkexec.a $(BUILD_DIR)/kexec.bin

$(BUILD_DIR):
	@mkdir -p $@

$(BUILD_DIR)/%.o: %.c *.h | $(BUILD_DIR)
	$(CC) -c $(CFLAGS) -o $@ $<

$(BUILD_DIR)/%.o: %.S | $(BUILD_DIR)
	$(CC) -c $(CFLAGS) -o $@ $<

$(BUILD_DIR)/libkexec.a: $(OBJS)
	$(AR) -rc $@ $(OBJS)

$(BUILD_DIR)/kexec.elf: $(BUILD_DIR)/libkexec.a kexec.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(BUILD_DIR)/libkexec.a $(BUILD_DIR)/kexec.elf $(BUILD_DIR)/kexec.bin $(OBJS)
