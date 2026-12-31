# Discoteca 3DS: make -j9 → build/Discoteca.cia y .3dsx
K ?= $(or $(DEVKITPRO),/opt/devkitpro)
VER := 112
B ?= build
# make OCULTA=1 B=build-oculta: sin icono en el menú HOME; se entra con START desde 3DS Sound
, := ,
AQ := $(CURDIR)
CR = $(K)/devkitARM/bin/arm-none-eabi-
T = $(K)/tools/bin/
ARCH = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CF = $(ARCH) -std=gnu11 -O2 -g -mword-relocations -ffunction-sections -fdata-sections -D__3DS__ -DVERSION=$(VER) $(EXTRA) \
     -Isrc -Iuikit/include -I$(B)/art -isystem $(K)/libctru/include -isystem $(K)/portlibs/3ds/include -Wall -Wno-format-truncation
SRC = $(notdir $(wildcard src/*.c)) $(filter-out look_frost.c look_night.c look_prism.c,$(notdir $(wildcard uikit/source/*.c)))
OBJ = $(addprefix $(B)/,$(SRC:.c=.o) ui_art.o art_stock.o part_art.o part_art_stock.o sound_data.o)
vpath %.c src uikit/source $(B)/art
.PHONY: todo clean
todo: $(B)/Discoteca.cia $(B)/Discoteca.3dsx
ART = $(B)/art/ui_art.h
$(ART): $(wildcard uikit/art/*.py uikit/icons/*.svg) uikit/include/ui_layout.h herramientas/arte.py
	@mkdir -p $(B)/art
	python3 -I uikit/art/art.py --app herramientas/arte.py --look stock --part $(B)/art/stock.part
	python3 -I uikit/art/art.py --app herramientas/arte.py --join $(B)/art stock
	printf '#define LOOKS_HELD 1\n#define LOOKS_BUILT(X) X(stock, STOCK)\n' > $(B)/art/looks_built.h
$(B)/art/ui_art.c $(B)/art/art_stock.c: $(ART)
$(B)/%.o: %.c $(ART) $(wildcard src/*.h) Makefile
	$(CR)gcc $(CF) -c -o $@ $<
$(B)/ui_art.o: $(ART)
	$(CR)gcc $(CF) -c -o $@ $(B)/art/ui_art.c
$(B)/art_stock.o: $(ART)
	$(CR)gcc $(CF) -c -o $@ $(B)/art/art_stock.c
$(B)/part_art.o: $(ART)
	$(CR)gcc $(CF) -c -o $@ $(B)/art/part_art.c
$(B)/part_art_stock.o: $(ART)
	$(CR)gcc $(CF) -c -o $@ $(B)/art/part_art_stock.c
$(B)/sound_data.o: uikit/source/sound_data.S $(ART)
	$(CR)gcc $(ARCH) -Iuikit/include -Wa,-Iuikit/sound -c -o $@ $<
$(B)/Discoteca.elf: $(OBJ)
	$(CR)gcc -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -Wl,-Map,$(B)/mapa.txt -o $@ $^ -L$(K)/portlibs/3ds/lib -L$(K)/libctru/lib \
	  -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lcitro2d -lcitro3d -lz -lctru -lm
$(B)/icono.smdh: recursos/icono.png
	$(T)bannertool makesmdh -s "Discoteca 3DS" -l "Discoteca 3DS: your music and ListenBrainz" -sl "Discoteca 3DS: tu música y ListenBrainz" -fl "Discoteca 3DS : votre musique et ListenBrainz" -p "ctos57" -i $< -r regionfree -f $(if $(OCULTA),,visible$(,))recordusage,nosavebackups -o $@
$(B)/cartel.bnr: recursos/cartel.png $(ART)
	$(T)bannertool makebanner -i $< -a $(B)/art/banner.wav -o $@
$(B)/Discoteca.3dsx: $(B)/Discoteca.elf $(B)/icono.smdh $(wildcard romfs/*)
	$(T)3dsxtool $< $@ --smdh=$(B)/icono.smdh --romfs=romfs
$(B)/Discoteca.cia: $(B)/Discoteca.elf $(B)/icono.smdh $(B)/cartel.bnr $(wildcard romfs/*) recursos/app.rsf
	$(CR)strip -o $(B)/limpio.elf $<
	$(T)makerom -f cia -o $@ -elf $(B)/limpio.elf -rsf recursos/app.rsf -icon $(B)/icono.smdh -banner $(B)/cartel.bnr -exefslogo -target t -ver $$(($(VER) * 16))
clean:
	rm -rf $(B)
