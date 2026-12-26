# Runs inside the devkitPPC container (see scripts/).
#   make lib    build/lib/libwiimagine.a, what every game is linked with
#   make app    build/wiimagine.dol
#   make game SRC=/work/game.c OUT=/work/game     one game: OUT.elf and OUT.dol
include $(DEVKITPPC)/wii_rules
B       := build
SHELL   := /bin/bash
export PATH := $(DEVKITPPC)/bin:$(DEVKITPRO)/tools/bin:$(PATH)
FLAGS   := -O2 -g -std=gnu17 $(MACHDEP) -Ilib -I$(LIBOGC_INC) -ffunction-sections -fdata-sections -MMD -MP
CFLAGS  := $(FLAGS) -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
LINK    := $(MACHDEP) -g -Wl,--gc-sections
LIBS    := -L$(LIBOGC_LIB) -lfat -lwiiuse -lbte -logc -lm

LIB_O   := $(patsubst lib/%.c,$(B)/lib/%.o,$(wildcard lib/*.c)) $(B)/lib/data.o
APP_O   := $(patsubst source/%.c,$(B)/app/%.o,$(wildcard source/*.c))
SHARED  := $(filter-out $(B)/lib/runtime.o,$(LIB_O))

.PHONY: lib app game clean
lib: $(B)/lib/libwiimagine.a
app: $(B)/wiimagine.dol

$(B)/lib/%.o: lib/%.c
	@mkdir -p $(@D)
	powerpc-eabi-gcc $(CFLAGS) -c $< -o $@
$(B)/lib/stub.bin: lib/stub.s
	@mkdir -p $(@D)
	powerpc-eabi-gcc $(MACHDEP) -nostdlib -Wl,-Ttext=0x80001800 -Wl,-e,_start $< -o $(B)/lib/stub.elf
	powerpc-eabi-objcopy -O binary -j .text $(B)/lib/stub.elf $@
$(B)/lib/data.o: lib/data.s $(B)/lib/stub.bin $(B)/gen/letters_game.bin
	powerpc-eabi-gcc $(MACHDEP) -c $< -o $@ -Wa,-I$(B)/lib -Wa,-I$(B)/gen
$(B)/lib/libwiimagine.a: $(LIB_O)
	rm -f $@ && powerpc-eabi-ar rcs $@ $^

$(B)/app/%.o: source/%.c $(B)/gen/screens.h
	@mkdir -p $(@D)
	powerpc-eabi-gcc $(CFLAGS) -I$(B)/gen -c $< -o $@
$(B)/wiimagine.elf: $(APP_O) $(SHARED)
	powerpc-eabi-gcc $(LINK) $^ -lwiikeyboard $(LIBS) -o $@
%.dol: %.elf
	elf2dol $< $@

# A game is written by a machine: -Wall as notes for it, never as a reason to refuse.
game:
	powerpc-eabi-gcc $(FLAGS) -Wall -Wno-unused -Werror=implicit-function-declaration -Werror=return-type -Werror=int-conversion -Werror=incompatible-pointer-types -c $(SRC) -o $(OUT).o
	powerpc-eabi-nm -u $(OUT).o > $(OUT).sym
	powerpc-eabi-gcc $(LINK) $(OUT).o $(B)/lib/libwiimagine.a $(LIBS) -o $(OUT).elf
	elf2dol $(OUT).elf $(OUT).dol
	rm -f $(OUT).o $(OUT).d

clean:
	rm -rf $(B)/lib $(B)/app $(B)/wiimagine.*
-include $(wildcard $(B)/lib/*.d $(B)/app/*.d)
