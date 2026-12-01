# A1ASM – editor + 6502/65C02 assembler for the Apple-1

A small line editor and two-pass assembler that runs on an Apple-1 (or clone). The program itself is plain NMOS
6502 code (`ca65 --cpu 6502`), **4095 bytes** (limit 4096, so it fits a 4K ROM), and relocatable at build time. It
assembles 65C02 code too (`.PC02`).

> **Status note.** The development sandbox had no cc65 toolchain, so `ca65`/`ld65` were never run here. The code
> was checked with a stand-in assembler and a 6502 emulator (`tests/emutest.py`: all 178 opcodes, editor,
> save/load, errors, directives, relocation, ROM layout, optional features). `prebuilt/` holds the image from that
> stand-in. If ca65/ld65 object to something on first build, please report it.

## Build

    make                      # image at $2000 (4K), work RAM from $3000, RAM up to $7FFF
    make ORG=0x4000           # relocate the image
    make RAMTOP=0x5FFF        # smaller machine
    make ORG=0xE000 RAMTOP=0x7FFF            # image in ROM at $E000, RAM up to $7FFF
    make ORG=0xE000 RAMTOP=0x7FFF WORK=0x1000   # ... with work RAM starting at $1000
    make FEATURES="ERRLINE" IMGSIZE=0x2000   # optional features need more than 4K
    make DISABLE=SYMLIST      # leave out the T command (4020 bytes)
    make test                 # emulator self-test (needs python3)

Outputs `build/a1asm.bin` (raw, loads at ORG) and `build/a1asm.woz` (Wozmon hex, ends with `2000R`). Paste the
`.woz` into Wozmon and it starts itself. Re-enter later **without losing the source** at `ORG+3` (e.g. `2003R`).
The Makefile fails if the image is bigger than `IMGSIZE` (default 4096).

Other options in `src/config.inc` (override with `make CA65FLAGS="-D SYMMAX=128"`): `KBD/KBDCR/DSP` addresses,
`WOZMON` (exit target), `DEFAULT_PC` ($0300), `SYMMAX` (256 symbols), `RUBOUT_UNDERSCORE`. The version number shown at
start-up is `.define VERSION "1.0"` in the same file; edit it there.

### Optional features (off by default, except `SYMLIST`, to stay within 4096 bytes)
| `FEATURES=` | Adds | |
|---|---|---|
| `SYMLIST` | 75 | `T` command: list the symbol table (**on by default**) |
| `ERRLINE` | 19 | errors also print the offending source line |
| `STARORG` | 22 | `* = addr` |
| `BINARY` | 10 | `%1010` numbers |
| `LOGIC` | 69 | operators `& | ^` |
| `RESFILL` | 40 | `.RES n,fill` |
| `ROCKWELL` | 126 | `RMBn SMBn BBRn BBSn` |

### Memory map
| Area | Address |
|---|---|
| program image (4K, never written to, so ROM is fine) | `ORG` … `ORG+IMGSIZE-1` |
| work RAM: line buffer, symbol table, then source text | `WORK` … `RAMTOP` |
| zero page (63 bytes used, 80 reserved) | `ZPBASE` … `ZPBASE+$4F` |

`WORK` defaults to `ORG+IMGSIZE`; if `ORG` is above `RAMTOP` (image in ROM) it defaults to `$2000`. Assembled output
is written straight to the target addresses; writing into `PROT…RAMTOP` (the assembler's own RAM, and its image in a
RAM build) is refused (`** PROT`). Keep your programs in low RAM (default `$0300` up to `WORK-1`) and your zero
page use below `ZPBASE`. For a ROM build, burn `build/a1asm.bin` at `ORG`.

## Commands
One prompt (`>`), one letter per command. `?` shows the list.

| Edit the text | | Assemble / run / transfer | |
|---|---|---|---|
| `A [n]` | add lines before line n, same as insert or at the end if no number | `M` | make: assemble; prints `entry-end` |
| `R n` | replace line n | `G [addr]` | go: run at the first `.ORG` or at addr/label |
| `D n [m]` | delete line(s) | `S` | save: print the source as Wozmon-style hex |
| `L [n [m]]` | list | `P` | paste: load hex made by `S` (empty line ends) |
| `N` | clear all (no confirmation) | `T` | table: list the symbols from the last assembly |
| | | `X` | print the warm-start address, jump to Wozmon |

`G` calls your code with `JSR`: end the program with **RTS** and you are back at the prompt. In input mode (`A`, `R`)
a line holding just `.` (or ESC) ends it, so blank lines can be entered. TAB is stored as one tab byte and moves to the
next multiple of 8 columns, both while typing and in listings. Backspace: `_`, BS or DEL; ESC cancels a line. Input is folded to upper
case. The CPU is chosen in the source: `.PC02` allows 65C02 code, `.P02` turns it off (default 6502).

## Saving and restoring source
1. At the prompt type `P`, paste the hex printed by `S` (any build), then an empty line. Bad pastes (`** HEX`,
   `** TEXT`, `** FULL`) leave your source untouched.
2. Or paste the dump into Wozmon (same `ORG`/`WORK` build) and re-enter at `ORG+3`: the warm start finds the text and
   adopts it if it is valid.

## Documentation
`docs/USERGUIDE.md` – user guide with worked examples, directive and instruction reference, error list.

## Tools
* `tools/bin2woz.py` – binary → Wozmon hex (`--org`, `--run`), or `--text` source → hex for `P`.
* `tools/gen_optab.py` – regenerates `src/optab.inc`.
* `examples/` – `hello.asm`, `countdown.asm`, `hexdump.asm`, `c02demo.asm` and their `.src.woz` files (paste after `P`).

Try it: `P`, paste `examples/hello.src.woz`, empty line, `M`, `G` → `HELLO, WORLD!`.
