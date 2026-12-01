; ---------------------------------------------------------------------------
; tables.inc -- small lookup tables
; ---------------------------------------------------------------------------
p10:    .word 1000, 100, 10, 1

modelen:                    ; operand bytes per addressing mode
        .byte 0,0,1,1,1,1,2,2,2,2,1,1,3,1,2

; candidate modes per operand form (bit 7 = needs zero page operand)
forms:
        .byte M_IMP,        M_ACC, $FF,   $FF     ; F_NONE
        .byte M_IMM,        $FF,   $FF,   $FF     ; F_IMM
        .byte M_ZP|$80,     M_ABS, M_REL, $FF     ; F_DIR
        .byte M_ZPX|$80,    M_ABX, $FF,   $FF     ; F_DIRX
        .byte M_ZPY|$80,    M_ABY, $FF,   $FF     ; F_DIRY
        .byte M_INY|$80,    $FF,   $FF,   $FF     ; F_INDY
        .byte M_INX|$80,    M_IAX, $FF,   $FF     ; F_INX
        .byte M_IZP|$80,    M_IND, $FF,   $FF     ; F_IND

; directives: name, 0, number.  A leading '.' is optional in source.
dirtab:
        .byte "ORG",0,    D_ORG
        .byte "BYTE",0,   D_BYTE
        .byte "DB",0,     D_BYTE
        .byte "WORD",0,   D_WORD
        .byte "DW",0,     D_WORD
        .byte "RES",0,    D_RES
        .byte "EQU",0,    D_EQU
        .byte "END",0,    D_END
        .byte "ASCIIZ",0, D_ASCIIZ
        .byte "P02",0,    D_P02
        .byte "PC02",0,   D_PC02
        .byte 0

dirjmp:
        .word d_org-1, d_byte-1, d_word-1, d_res-1, d_equ-1
        .word d_end-1, d_asciiz-1, d_p02-1, d_pc02-1

; Rockwell/WDC bit instructions: name, base opcode (+ bit*16)
.if OPT_ROCKWELL
rktab:
        .byte "RMB", $07
        .byte "SMB", $87
        .byte "BBR", $0F
        .byte "BBS", $8F
.endif

; command letters and handlers (address-1, entered with RTS)
cmdtab:
        .byte 'A'
        .word ed_add-1
        .byte 'R'
        .word ed_repl-1
        .byte 'D'
        .word ed_del-1
        .byte 'L'
        .word ed_list-1
        .byte 'N'
        .word ed_new-1
.if OPT_SYMLIST
        .byte 'T'
        .word ed_syms-1
.endif
        .byte 'M'
        .word assemble-1
        .byte 'G'
        .word run-1
        .byte 'S'
        .word save-1
        .byte 'P'
        .word load-1
        .byte 'X'
        .word exit-1
        .byte '?'
        .word help-1
NCMD = 11+OPT_SYMLIST
