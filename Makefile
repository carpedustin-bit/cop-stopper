# Cop Stopper: Tryone Edition - Nintendo DS build (devkitPro / libnds)
ifeq ($(strip $(DEVKITARM)),)
$(error "Set DEVKITARM first, e.g. export DEVKITARM=/opt/devkitpro/devkitARM")
endif
include $(DEVKITARM)/ds_rules

TARGET  := copstopper
ARCH    := -march=armv5te -mtune=arm946e-s
CFLAGS  := -O2 -Wall $(ARCH) -DARM9 -I$(LIBNDS)/include -ffunction-sections -fdata-sections
LDFLAGS := -specs=ds_arm9.specs -g $(ARCH) -Wl,--gc-sections -L$(LIBNDS)/lib
LIBS    := -lnds9 -lm

all: $(TARGET).nds

$(TARGET).elf: main.c
	$(CC) $(CFLAGS) main.c -o $@ $(LDFLAGS) $(LIBS)

$(TARGET).nds: $(TARGET).elf
	ndstool -c $@ -9 $<

clean:
	rm -f $(TARGET).elf $(TARGET).nds
