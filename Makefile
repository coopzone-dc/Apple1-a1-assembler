# a1asm -- Apple-1 6502/65C02 editor/assembler  (ca65 / ld65)
#
#   make                       4K image at $2000, work RAM from $3000, RAM to $7FFF
#   make ORG=0x4000            relocate the image (RAM or ROM)
#   make ORG=0xE000 RAMTOP=0x7FFF   image in ROM at $E000, RAM up to $7FFF
#   make WORK=0x2000           start of work RAM (default ORG+IMGSIZE, or $2000
#                              when ORG is above RAMTOP)
#   make RAMTOP=0x7FFF         last usable RAM address
#   make ZPBASE=0x80           zero page block (80 bytes) used by the program
#   make FEATURES="ERRLINE"    switch on optional features (see src/config.inc):
#                              ROCKWELL LOGIC RESFILL STARORG BINARY ERRLINE
#   make DISABLE=SYMLIST       switch off the T command (on by default)
#   make IMGSIZE=0x2000        allow an 8K image (needed once you add features)
#   make test                  run the emulator self-test (needs python3)
#
# Output: build/a1asm.bin  raw image (loads at ORG, must fit IMGSIZE; default 4096)
#         build/a1asm.woz  Wozmon hex, paste into the Apple-1, then  ORG R

ORG     ?= 0x2000
RAMTOP  ?= 0x7FFF
ZPBASE  ?= 0x80
IMGSIZE ?= 0x1000
FEATURES ?=
DISABLE ?=
CA65    ?= ca65
LD65    ?= ld65
CA65FLAGS ?=

# default work RAM: just above the image, unless the image is above RAMTOP (ROM)
ifndef WORK
ifeq ($(shell [ $$(( $(ORG) )) -gt $$(( $(RAMTOP) )) ] && echo rom),rom)
WORK := 0x2000
else
WORK := $(shell printf '0x%X' $$(( $(ORG) + $(IMGSIZE) )))
endif
endif

# lowest protected address: the image too if it is in RAM below/next to the work RAM
ifndef PROT
PROT := $(shell o=$$(( $(ORG) )); w=$$(( $(WORK) )); r=$$(( $(RAMTOP) )); \
          if [ $$o -gt $$r ] || [ $$w -lt $$o ]; then echo $$w; else echo $$o; fi)
endif

# the linker wants plain numbers; printf converts 0x.. to decimal
ORG_D     := $(shell printf '%d' $(ORG))
RAMTOP_D  := $(shell printf '%d' $(RAMTOP))
ZPBASE_D  := $(shell printf '%d' $(ZPBASE))
WORK_D    := $(shell printf '%d' $(WORK))
PROT_D    := $(shell printf '%d' $(PROT))
IMGSIZE_D := $(shell printf '%d' $(IMGSIZE))

FEATFLAGS := $(foreach f,$(FEATURES),-D OPT_$(f)=1) $(foreach f,$(DISABLE),-D OPT_$(f)=0)
# features as seen by the self-test (SYMLIST is on unless disabled)
TESTFEAT := $(strip $(FEATURES) $(if $(filter SYMLIST,$(DISABLE)),,SYMLIST))

SRC := $(wildcard src/*.s) $(wildcard src/*.inc)

all: build/a1asm.bin build/a1asm.woz

build:
	mkdir -p build

build/a1asm.o: $(SRC) | build
	$(CA65) --cpu 6502 -I src -l build/a1asm.lst $(FEATFLAGS) $(CA65FLAGS) -o $@ src/a1asm.s

build/a1asm.bin: build/a1asm.o a1asm.cfg
	$(LD65) -C a1asm.cfg -D ORG=$(ORG_D) -D RAMTOP=$(RAMTOP_D) -D ZPBASE=$(ZPBASE_D) \
	    -D WORK=$(WORK_D) -D PROT=$(PROT_D) -D IMGSIZE=$(IMGSIZE_D) \
	    -m build/a1asm.map -o $@ build/a1asm.o
	@size=$$(wc -c < $@); echo "image size: $$size bytes (limit $(IMGSIZE_D))"; \
	 test $$size -le $(IMGSIZE_D)

build/a1asm.woz: build/a1asm.bin tools/bin2woz.py
	python3 tools/bin2woz.py --org $(ORG) --run -o $@ build/a1asm.bin

# regenerate the opcode tables (only needed if tools/gen_optab.py changes)
src/optab.inc: tools/gen_optab.py
	python3 tools/gen_optab.py > $@

test: build/a1asm.bin
	python3 tests/emutest.py build/a1asm.bin $(ORG) $(RAMTOP) $(ZPBASE) $(WORK) "$(shell echo $(TESTFEAT) | tr 'A-Z' 'a-z' | tr ' ' ',')"

clean:
	rm -rf build

.PHONY: all test clean
