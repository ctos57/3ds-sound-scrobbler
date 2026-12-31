# make  (o: make OUT=dir EXTRA="-DLB_HOST=...")
# make SIN_DISCOTECA=1: START no abre Discoteca 3DS
# make SIN_PANEL=1: temporizador con el mensaje de Luma en vez del panel
DEVKITPRO ?= /opt/devkitpro
T3GX ?= 3gxtool
OUT ?= build
CC := $(DEVKITPRO)/devkitARM/bin/arm-none-eabi-gcc
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := $(ARCH) -O2 -Wall -Wextra -mword-relocations -ffunction-sections -fdata-sections -D__3DS__ -D_GNU_SOURCE \
  -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include $(EXTRA)
LIBS := -L$(DEVKITPRO)/portlibs/3ds/lib -L$(DEVKITPRO)/libctru/lib -lmbedtls -lmbedx509 -lmbedcrypto -lctru -lm
SRC := src/start.s src/main.c src/net.c src/tags.c src/tracker.c src/queue.c src/timer.c src/apagado.c src/idioma.c
ifndef SIN_DISCOTECA
CFLAGS += -DDISCOTECA_START
SRC += src/salto.c
endif
ifdef SIN_PANEL
CFLAGS += -DSIN_PANEL
else
SRC += src/ui.c src/panel.c
endif
$(OUT)/scrobbler.3gx: $(OUT)/scrobbler.elf plugin.plgInfo
	$(T3GX) -s $< plugin.plgInfo $@
$(OUT)/scrobbler.elf: $(SRC) $(wildcard src/*.h) 3gx.ld Makefile
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(SRC) -nostartfiles -T 3gx.ld -Wl,--gc-sections,--section-start,.text=0x07000100,-Map,$(OUT)/map $(LIBS) -o $@
