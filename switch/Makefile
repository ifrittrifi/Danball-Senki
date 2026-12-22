# Jalankan dari root repo: make -f switch/Makefile -j4
ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO belum diset)
endif

PREFIX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-
CC     := $(PREFIX)gcc
P      := third_party/psprecomp
OUT    := out/nx
ARCH   := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := $(ARCH) -O1 -g0 -w -std=gnu11 -ffunction-sections -ffp-contract=off \
          -fno-strict-aliasing -fwrapv -foptimize-sibling-calls -fno-var-tracking \
          -D__SWITCH__ -D_GNU_SOURCE -DPSP_MEM_FAST -include switch/nx_compat.h \
          -I$(P)/include -Igenerated -I$(DEVKITPRO)/libnx/include

SRCS := switch/main.c \
        $(addprefix $(P)/src/,cpu.c mem.c dispatch.c ctors.c render.c vfpu.c \
          hle/hle.c hle/sysmem.c hle/threadman.c hle/display.c hle/ge.c \
          hle/sascore.c hle/iofilemgr.c hle/misc.c) \
        $(wildcard generated/*.c)
OBJS := $(SRCS:%.c=$(OUT)/%.o)

all: $(OUT)/Danball-Senki.nro

$(OUT)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/Danball-Senki.elf: $(OBJS)
	$(CC) $(ARCH) -specs=$(DEVKITPRO)/libnx/switch.specs -Wl,--gc-sections $(OBJS) -L$(DEVKITPRO)/libnx/lib -lnx -lm -o $@

$(OUT)/Danball-Senki.nro: $(OUT)/Danball-Senki.elf switch/icon.jpg
	$(DEVKITPRO)/tools/bin/nacptool --create "Danball Senki W" "homebrew" "0.1" $(OUT)/dsw.nacp
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(OUT)/dsw.nacp --icon=switch/icon.jpg
