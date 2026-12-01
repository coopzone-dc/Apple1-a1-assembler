# A1ASM User Guide

A1ASM is a line editor and two-pass assembler that runs on your Apple-1 (or clone). You type 6502 or 65C02
assembly source, assemble it straight into memory, run it, and get back to the prompt with an `RTS`. Source can
be saved as Wozmon-style hex and pasted back later. The program fits in **4096 bytes** (4095 as built), so it can live in a 4K ROM.

## 1. Starting

Paste `a1asm.woz` (built by `make`, or `prebuilt/a1asm_2000.woz`) into Wozmon. It ends with `2000R`, so the
program starts by itself and shows its title with the version number, its commands, then the `>` prompt:

    A1ASM V1.0
    A)DD R)EPL D)EL L)IST N)EW
    M)AKE G)O T)ABLE S)AVE P)ASTE X)IT
    >

(The version is set by `.define VERSION "1.0"` in `src/config.inc`; the same screen appears for `?`.)
Everything is typed as a line ending with RETURN. Input is folded to upper case. Commands are one letter; the
rest of the line holds arguments.

* **Cold start** at `ORG` (`2000R`) clears the source.
* **Warm start** at `ORG+3` (`2003R`) keeps the source in memory, or adopts source you pasted into Wozmon (section 4).

Line editing: `_`, Backspace or Delete erases the last character; ESC cancels the line. The TAB key stores a tab
character (one byte). It moves to the next multiple of 8 columns (counted from the start of the text) both as you type
and in `L` listings, so the two always agree. Lines are limited to 78 characters.
Numbers after a command may follow it directly or after a space (`D5`, `D 5`, `R5`, `L2 3` ...); a range needs a space
between its two numbers.

## 2. Commands

| Command | What it does |
|---|---|
| `A` / `A n` | **Add** lines at the end of the source, or before line *n*. The prompt becomes the line number; a line containing just `.` (or ESC) ends input. Empty lines are accepted as blank lines. |
| `R n` | **Replace** line *n*: the old line is shown, type the new one. `.` or ESC keeps the old one. |
| `D n` / `D n m` | **Delete** line *n*, or lines *n* to *m* (separate the numbers with a space). |
| `L` / `L n` / `L n m` | **List** all lines, from line *n* to the end, or lines *n* to *m*. |
| `N` | **New**: clear all source at once (no confirmation). |
| `M` | **Make**: assemble (two passes) straight into memory. Prints `entry-end`, e.g. `0300-0306`. |
| `G` / `G addr` | **Go**: run the program at the first `.ORG`, or at *addr* (a number or label, e.g. `G START`). An address you give stays the default for later `G` commands until the next `M`. |
| `S` | **Save**: print the source as Wozmon-style hex. |
| `P` | **Paste**: load source from hex made by `S`. An empty line ends the paste. |
| `X` | Print the warm-start address and jump to Wozmon. |
| `?` | Show the command list. |
| `T` | **Table**: list the symbol table from the last assembly (see 3.7). |

Line numbers are shown as four digits (`0001` ... `9999`). They are positions, not stored labels: adding or
deleting renumbers what follows.

## 3. Examples

### 3.1 First program

    >A
    0001         .ORG $0300
    0002 START:  LDA #$C1
    0003         JSR $FFEF
    0004         RTS
    0005 .
    >M
    0300-0306
    >G
    A>

* Lines starting with a space (or tab) are instructions. A name in column 1 is a **label**.
* `$FFEF` is the Wozmon `ECHO` routine; it prints the character in A. `$C1` is `A` with bit 7 set.
* `RTS` returns to A1ASM, which simply shows the prompt again (here right after the `A` the program printed).

### 3.2 Countdown (loop and branch)

    ; COUNTDOWN - prints 9876543210
    ECHO    = $FFEF
            .ORG $0300
    START:  LDX #9
    LOOP:   TXA
            CLC
            ADC #'0'
            ORA #$80
            JSR ECHO
            DEX
            BPL LOOP
            LDA #$8D
            JSR ECHO
            RTS

`ECHO = $FFEF` defines a constant. `'0'` is the character code of `0`. Output: `9876543210`.

### 3.3 A table and a subroutine

    ECHO    = $FFEF
    COUNT   = 5
            .ORG $0300
    START:  LDX #0
    NEXT:   LDA TABLE,X
            JSR PRHEX
            LDA #$A0            ; space
            JSR ECHO
            INX
            CPX #COUNT
            BNE NEXT
            LDA #$8D
            JSR ECHO
            RTS

    PRHEX:  PHA
            LSR A
            LSR A
            LSR A
            LSR A
            JSR NIB
            PLA
            AND #$0F
    NIB:    ORA #'0'
            CMP #'9'+1
            BCC OUT
            ADC #6
    OUT:    ORA #$80
            JMP ECHO

    TABLE:  .BYTE $12,$AB,$FF,$00,$7E

Output: `12 AB FF 00 7E`. `TABLE` is used before it is defined — forward references are fine. Blank lines are
fine in the source (press RETURN on an empty line); type `.` on a line by itself to finish.

### 3.4 65C02 code

    ; 65C02 DEMO
            .PC02
    ECHO    = $FFEF
    COUNT   = $40
            .ORG $0300
    START:  STZ COUNT          ; 65C02: store zero
            LDX #5
    AGAIN:  INC COUNT
            DEX
            BNE AGAIN
            LDA COUNT
            CLC
            ADC #'0'
            ORA #$80
            JSR ECHO
            LDA #$8D
            JSR ECHO
            BRA DONE           ; 65C02: branch always
            NOP
    DONE:   RTS

`.PC02` enables 65C02 instructions from that point; `.P02` turns them off again. Every assembly starts in 6502
mode, so without `.PC02` the `STZ` is rejected (`** OPT` or `** MODE`). The assembler itself runs on a plain
6502 and can *produce* 65C02 code; only run that code on a 65C02 machine.

### 3.5 Fixing an error

Assembly stops at the first error and tells you the line number:

    >M

    ** UDF LINE 0003

    >

Use `R 3` to replace the line (or `D 3`), then `M` again. (A build with `FEATURES=ERRLINE` also prints the
offending line.)

### 3.6 Editing

    >R 3
    0003         LDA NOWHERE
    0003         NOP
    >L
    0001         .ORG $0300
    0002 START:  LDA #$C1
    0003         NOP
    0004         JSR $FFEF
    0005         RTS
    >D 3
    >L 3 4
    0003         JSR $FFEF
    0004         RTS

`R 3` shows the old line, then the prompt for its replacement. `A 2` would add new lines before line 2.

### 3.7 The symbol table

After `M`, type `T` to see every label and constant with its value (hex), in the order they were defined, one per line.
For the first program in 3.1:

    >T
    START    0300
    >

Names are shown with their first 8 characters. Constants (`NAME = value`) and labels are listed alike. The table
belongs to the last assembly: if the assembly stopped on an error it holds the symbols seen so far, it does not
update when you edit the source until you run `M` again, and it is empty (nothing is printed) before the first
assembly. The table holds 256 symbols (`** FULL` when it overflows).

## 4. Saving and loading source

`S` prints the source as hex lines, ending with a `00` byte:

    >S

    3B51: 20 20 20 20 20 20 20 20
    3B59: 2E 4F 52 47 20 24 30 33
    3B61: 30 30 0D 53 54 41 52 54
    3B69: 3A 20 20 4C 44 41 20 23
    3B71: 24 43 31 0D 20 20 20 20
    3B79: 20 20 20 20 4A 53 52 20
    3B81: 24 46 46 45 46 0D 20 20
    3B89: 20 20 20 20 20 20 52 54
    3B91: 53 0D 00

(the addresses are those of the source buffer in RAM; yours depend on the build). To keep it, capture the terminal
text and store it in a file on your computer.

**To load it back, either:**

1. type `P`, paste the saved lines, then press RETURN on an empty line. It answers `OK`. This works on any build.
   (If you type `P` by mistake, just press RETURN: it says `NO DATA` and your source is kept.)
2. exit with `X`, paste the saved lines **into Wozmon**, then type `2003R` (that is `ORG+3`). The warm start finds
   the pasted text and adopts it (the dump must come from the same `ORG`/`WORK` build).

`P` is careful with your existing source: the pasted data is checked first (hex digits and 2-digit bytes, optional
`AAAA:` addresses, and the result must be proper source text ending in a complete line and the final `00`). If
anything is wrong you get `** HEX` (not a hex dump, e.g. ordinary source text) or `** TEXT` (valid hex but not
source text) and the source already in memory is left untouched. The new text is staged in free memory above the
current source, so there must be room for both at once; otherwise you get `** FULL` (use `N` to clear first, then
paste).

On your computer, `tools/bin2woz.py --text prog.asm -o prog.src.woz` turns a text source file into the same
format, so you can edit on a PC and load with `P`.

## 5. Memory and safety

* The program image sits at `ORG` (default `$2000`, 4096 bytes); it can be in ROM. Work RAM (tables, then your
  source text) runs from `WORK` (default `ORG+IMGSIZE` = `$3000`) to `RAMTOP` (default `$7FFF`).
* Assembled code is written to the address in your `.ORG` (default `$0300`). Writing into the assembler's RAM
  (`PROT` to `RAMTOP`, normally the image and work area) gives `** PROT`.
* The assembler uses 63 bytes of zero page from `ZPBASE` (default `$80-$CF` reserved). It does not stop you from
  writing there, so keep your own zero page use below `$80`; Wozmon uses `$24-$2B`.
* `G` runs your code with `JSR` and clears decimal mode first. End with `RTS` to return. If your code jumps to
  Wozmon instead, re-enter at `ORG+3`.

## 6. Source language reference

### 6.1 Line format

    label:   MNEMONIC operand      ; comment

* A label starts in **column 1**; the colon is optional. Mnemonics and directives must be **indented** (a space or
  tab), or they would be read as labels.
* A line may be just a label, just a comment, or empty.
* Names: letters, digits and `_`, not starting with a digit; the first 8 characters are significant. (With the
  default `RUBOUT_UNDERSCORE`, typing `_` is a backspace, so underscores can't be typed at the keyboard.)
* `NAME = expr`, `NAME EQU expr` and `NAME .EQU expr` define a constant.

### 6.2 Numbers and expressions

| Form | Meaning |
|---|---|
| `123` | decimal |
| `$FF` | hexadecimal |
| `'A'` | character code |
| `NAME` | symbol value |
| `*` | current address (start of the instruction) |

Operators: `+` and `-`, evaluated strictly **left to right** with no precedence and no parentheses. Prefix `<`
gives the low byte and `>` the high byte of the next term; prefix `-` negates. So `#<TABLE+1` means (low byte of
TABLE) + 1. To take the low byte of a sum, define it first: `T1 = TABLE+1`, then `LDA #<T1`.

Values are 16 bit. A one-byte operand must be 0-255 (or -128 to -1) or the line fails with `** RANGE`.
Optional features (section 8) add `%1010` binary numbers, the operators `& | ^`, and `* = addr`.

### 6.3 Directives

A leading `.` is optional (`.BYTE` or `BYTE`).

| Directive | Aliases | Meaning |
|---|---|---|
| `.ORG expr` | | Set the assembly address. The first one also sets the default `G` address. Needs a value already defined. |
| `.BYTE a,b,...` | `.DB` | Bytes. Items are expressions or `"strings"`. |
| `.ASCIIZ "text"` | | As `.BYTE`, plus a terminating `$00`. |
| `.WORD a,b,...` | `.DW` | 16-bit values, low byte first. |
| `.RES n` | | Reserve *n* bytes (advance the address, write nothing). |
| `.EQU` / `=` | `EQU` | Define a constant; needs already-defined values. |
| `.END` | | Stop assembling here. |
| `.P02` | | Assemble 6502 instructions only (the default). |
| `.PC02` | | Allow 65C02 instructions. |

Strings use double quotes (`"HI"`). The Apple-1 terminal has no lower case.

### 6.4 Addressing modes

| Syntax | Mode | Example |
|---|---|---|
| (none) | implied | `RTS` |
| `A` | accumulator | `ASL A` |
| `#expr` | immediate | `LDA #$10` |
| `expr` | zero page / absolute / relative | `LDA $10`, `LDA $1234`, `BNE LOOP` |
| `expr,X` | zero page,X / absolute,X | `LDA TABLE,X` |
| `expr,Y` | zero page,Y / absolute,Y | `LDA TABLE,Y` |
| `(expr)` | indirect (JMP), or zero-page indirect (65C02) | `JMP (VEC)`, `LDA (PTR)` |
| `(expr,X)` | indexed indirect; `JMP (abs,X)` on 65C02 | `LDA (PTR,X)` |
| `(expr),Y` | indirect indexed | `LDA (PTR),Y` |

Zero page or absolute is chosen from the value: below $100 and already defined means zero page. A symbol defined
later in the source is assumed absolute, so define zero-page names (`PTR = $10`) before use. Branches reach -128 to
+127 bytes; farther gives `** RANGE`.

### 6.5 Instruction reference

`*` = 65C02 only form; `†` = 65C02 only mnemonic. `zp`, `abs` and `label` take expressions.

| Mnemonic | Meaning | Operand forms |
|---|---|---|
| `ADC` | Add with carry | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `AND` | Logical AND | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `ASL` | Shift left | A, zp, zp,X, abs, abs,X |
| `BCC` | Branch if carry clear | label |
| `BCS` | Branch if carry set | label |
| `BEQ` | Branch if equal (Z set) | label |
| `BIT` | Test bits | #n*, zp, zp,X*, abs, abs,X* |
| `BMI` | Branch if minus | label |
| `BNE` | Branch if not equal | label |
| `BPL` | Branch if plus | label |
| `BRA`† | Branch always | label |
| `BRK` | Break | implied |
| `BVC` | Branch if overflow clear | label |
| `BVS` | Branch if overflow set | label |
| `CLC` | Clear carry | implied |
| `CLD` | Clear decimal | implied |
| `CLI` | Clear interrupt disable | implied |
| `CLV` | Clear overflow | implied |
| `CMP` | Compare A | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `CPX` | Compare X | #n, zp, abs |
| `CPY` | Compare Y | #n, zp, abs |
| `DEC` | Decrement | A*, zp, zp,X, abs, abs,X |
| `DEX` | Decrement X | implied |
| `DEY` | Decrement Y | implied |
| `EOR` | Exclusive OR | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `INC` | Increment | A*, zp, zp,X, abs, abs,X |
| `INX` | Increment X | implied |
| `INY` | Increment Y | implied |
| `JMP` | Jump | abs, (abs), (abs,X)* |
| `JSR` | Jump to subroutine | abs |
| `LDA` | Load A | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `LDX` | Load X | #n, zp, zp,Y, abs, abs,Y |
| `LDY` | Load Y | #n, zp, zp,X, abs, abs,X |
| `LSR` | Shift right | A, zp, zp,X, abs, abs,X |
| `NOP` | No operation | implied |
| `ORA` | Logical OR | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `PHA` | Push A | implied |
| `PHP` | Push status | implied |
| `PHX`† | Push X | implied |
| `PHY`† | Push Y | implied |
| `PLA` | Pull A | implied |
| `PLP` | Pull status | implied |
| `PLX`† | Pull X | implied |
| `PLY`† | Pull Y | implied |
| `ROL` | Rotate left | A, zp, zp,X, abs, abs,X |
| `ROR` | Rotate right | A, zp, zp,X, abs, abs,X |
| `RTI` | Return from interrupt | implied |
| `RTS` | Return from subroutine | implied |
| `SBC` | Subtract with carry | #n, zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `SEC` | Set carry | implied |
| `SED` | Set decimal | implied |
| `SEI` | Set interrupt disable | implied |
| `STA` | Store A | zp, zp,X, abs, abs,X, abs,Y, (zp,X), (zp),Y, (zp)* |
| `STX` | Store X | zp, zp,Y, abs |
| `STY` | Store Y | zp, zp,X, abs |
| `STZ`† | Store zero | zp, zp,X, abs, abs,X |
| `TAX` | A to X | implied |
| `TAY` | A to Y | implied |
| `TRB`† | Test and reset bits | zp, abs |
| `TSB`† | Test and set bits | zp, abs |
| `TSX` | S to X | implied |
| `TXA` | X to A | implied |
| `TXS` | X to S | implied |
| `TYA` | Y to A | implied |

**Bit instructions** (R65C02/W65C02, only with `FEATURES=ROCKWELL`): `RMB0`-`RMB7` and `SMB0`-`SMB7` take a
zero-page address (reset/set bit); `BBR0`-`BBR7` and `BBS0`-`BBS7` take `zp,label` (branch if bit reset/set), e.g.
`BBR3 FLAGS,SKIP`.

### 6.6 Error messages

An error is shown as `** MESSAGE LINE nnn` and returns to the prompt.

| Message | Cause |
|---|---|
| `SN` | Bad line, operand or expression, or something left over after the operand. |
| `UDF` | A symbol was never defined. |
| `DUP` | A label or constant defined twice. |
| `RANGE` | Value does not fit a byte, or a branch is too far. |
| `MODE` | The mnemonic does not support that operand (or needs `.PC02`). |
| `OPT` | Unknown mnemonic or directive. |
| `FULL` | Source buffer or symbol table (256 symbols) full, or a `P` paste is too big (see section 4). |
| `PROT` | Output would overwrite the assembler's RAM. |
| `FWD REF` | `.ORG`, `.RES` or `.EQU` used a symbol that is not defined yet. |
| `HEX` | `P` got something that is not a hex dump (for example ordinary source text). |
| `TEXT` | `P` got valid hex, but the bytes are not source text (wrong data, or an incomplete dump). |

## 7. Quick tips

* Keep an `RTS` at the end so `G` returns to the prompt.
* Define constants and zero-page names at the top of the source.
* `L` often; line numbers change after adds and deletes.
* Save (`S`) before experimenting with code that may crash the machine, and keep the saved text.

## 8. Build options and size

The default build is 4095 bytes (limit 4096) and includes the `T` command. More features are switched on at build
time with `make FEATURES="..."` (and `IMGSIZE=0x2000` once the image passes 4096; the work RAM then starts higher
automatically). `make DISABLE=SYMLIST` leaves out `T` (4020 bytes). Measured cost of each:

| Feature | Adds | What it gives |
|---|---|---|
| `SYMLIST` | 75 bytes | `T` command (**on by default**) |
| `ERRLINE` | 19 bytes | errors also print the offending source line |
| `STARORG` | 22 bytes | `* = $0300` as an alternative to `.ORG` |
| `BINARY` | 10 bytes | `%1010` binary numbers |
| `LOGIC` | 69 bytes | expression operators `&  |  ^` |
| `RESFILL` | 40 bytes | `.RES n,fill` |
| `ROCKWELL` | 126 bytes | `RMBn SMBn BBRn BBSn` bit instructions |

Everything on: 4381 bytes, so an 8K image. Example: `make FEATURES="ERRLINE STARORG" IMGSIZE=0x2000`.
