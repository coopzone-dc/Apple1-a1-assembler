; ---------------------------------------------------------------------------
; a1asm -- editor + 6502/65C02 assembler for an Apple-1 (or clone)
; Written for the NMOS 6502; build with ca65/ld65 (see Makefile).
; ---------------------------------------------------------------------------
        .p02
        .include "config.inc"
        .include "vars.inc"
        .import __RAMTOP__, __PROT__

        .segment "STARTUP"
start:      jmp coldstart           ; ORG+0 : cold start (clears source)
restart:    jmp warmstart           ; ORG+3 : warm start (keeps source)

        .segment "CODE"
        .include "main.inc"
        .include "io.inc"
        .include "editor.inc"
        .include "symtab.inc"
        .include "expr.inc"
        .include "asm.inc"

        .segment "RODATA"
        .include "tables.inc"
        .include "optab.inc"
