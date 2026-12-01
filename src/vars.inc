; ---------------------------------------------------------------------------
; vars.inc -- zero page and RAM variables
; ---------------------------------------------------------------------------
.segment "ZEROPAGE" : zeropage

ptr:      .res 2            ; general pointer
ptr2:     .res 2
sa:       .res 2            ; block move source
da:       .res 2            ; block move destination
ps:       .res 2            ; inline string pointer (puts)
srcend:   .res 2            ; -> $00 terminator after the last source line
asp:      .res 2            ; source read pointer during assembly
pc:       .res 2            ; assembly program counter
val:      .res 2            ; expression result
lhs:      .res 2            ; expression left operand / scratch
lblp:     .res 2            ; -> symbol entry of label on current line
mp:       .res 2            ; -> opcode entries of the current mnemonic
runaddr:  .res 2            ; entry address for R)UN
lineno:   .res 2            ; current line number
argn:     .res 2            ; editor args
argm:     .res 2
cnt2:     .res 2
dl:       .res 2

t0:       .res 1
t1:       .res 1
t2:       .res 1
cur:      .res 1            ; parse cursor into linebuf
pass:     .res 1
cpu:      .res 1            ; 0 = 6502, 1 = 65C02 (current)
escf:     .res 1            ; set by getline when ESC was pressed
fwd:      .res 1            ; last expression had a forward reference
form:     .res 1
mode:     .res 1
opc:      .res 1
radix:    .res 1
cnt:      .res 1
opchr:    .res 1
endflag:  .res 1
orgseen:  .res 1
len:      .res 1
stksave:  .res 1
asmact:   .res 1            ; assembling (errors show the line)
tok:      .res 8            ; current identifier, zero padded

.segment "BSS"

linebuf:  .res LINEMAX+2
symtab:   .res SYMMAX*SYMSIZE+1   ; first byte 0 = end of table
srcbuf:                     ; source text lives from here to RAMTOP

SYMLIM = symtab + SYMMAX*SYMSIZE
