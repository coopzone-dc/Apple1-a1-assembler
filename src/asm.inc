; ---------------------------------------------------------------------------
; asm.inc -- two pass assembler core
; ---------------------------------------------------------------------------

; dopass: run one pass over the whole source
dopass:
    lda #<DEFAULT_PC
    sta pc
    sta runaddr
    lda #>DEFAULT_PC
    sta pc+1
    sta runaddr+1
    lda #0
    sta orgseen
    sta endflag
    sta lineno
    sta lineno+1
    sta cpu                 ; each pass starts as plain 6502
    lda #<srcbuf
    sta asp
    lda #>srcbuf
    sta asp+1
@loop:
    lda endflag
    bne @done
    ldy #0
    lda (asp),y
    beq @done
    jsr fetchline
    inc lineno
    bne @asm
    inc lineno+1
@asm:
    jsr asmline
    jmp @loop
@done:
    rts

; fetchline: copy next source line to LINEBUF (zero terminated)
fetchline:
    ldy #0
    ldx #0
@loop:
    lda (asp),y
    iny
    cmp #CR
    beq @end
    cpx #LINEMAX
    bcs @loop
    sta linebuf,x
    inx
    bne @loop
@end:
    lda #0
    sta linebuf,x
    clc
    tya
    adc asp
    sta asp
    bcc @done
    inc asp+1
@done:
    rts

; asmline: assemble the line in LINEBUF
asmline:
    lda #0
    sta cur
    sta lblp+1
    lda linebuf
    beq @rts
    cmp #';'
    beq @rts
.if OPT_STARORG
    cmp #'*'
    beq @stmt
.endif
    cmp #' '+1
    bcc @stmt
    jsr getword             ; a label
    beq @syn
    lda pc
    sta val
    lda pc+1
    sta val+1
    jsr symdef
    lda ptr
    sta lblp
    lda ptr+1
    sta lblp+1
    jsr peek
    cmp #':'
    bne @stmt
    inc cur
    bne @stmt               ; (always)
@rts:
    rts
@syn:
    jmp syntax
@stmt:
    jsr skipsp
    cmp #0
    beq @rts
    cmp #';'
    beq @rts
    cmp #'='
    bne @s1
    inc cur
    jmp d_equ
@s1:
.if OPT_STARORG
    cmp #'*'
    bne @s2
    inc cur
    jsr skipsp
    cmp #'='
    bne @syn
    inc cur
    jmp d_org
@s2:
.endif
    cmp #'.'
    bne @s3
    inc cur
@s3:
    jsr getword
    beq @syn
    ldx #0                  ; directive?
@dnext:
    lda dirtab,x
    beq @mnem               ; end of table
    ldy #0
@dcmp:
    lda dirtab,x
    cmp tok,y
    bne @dmiss
    cmp #0
    beq @dhit
    inx
    iny
    jmp @dcmp
@dmiss:
    lda dirtab,x
    beq @dend
    inx
    bne @dmiss
@dend:
    inx
    inx
    jmp @dnext
@dhit:
    inx
    lda dirtab,x
    asl a
    tax
    lda dirjmp+1,x
    pha
    lda dirjmp,x
    pha
    rts
@mnem:
    jmp domnem

; chkend: only blanks or a comment may remain
chkend:
    jsr skipsp
    cmp #0
    beq @ok
    cmp #';'
    beq @ok
    jmp syntax
@ok:
    rts

; chkbyte: VAL must fit a byte (0..255 or -128..-1)
chkbyte:
    lda val+1
    beq @ok
    cmp #$FF
    bne @err
@ok:
    rts
@err:
    jmp err_range

; emit: store A at PC (pass 2) and advance PC
emit:
    ldx pass
    cpx #2
    bne @adv
    jsr protcheck
    ldy #0
    sta (pc),y
@adv:
    inc pc
    bne @done
    inc pc+1
@done:
    rts

; protcheck: refuse to write into PROT..RAMTOP (the assembler's RAM
; and, in a RAM build, its program image).  Preserves A.
protcheck:
    pha
    lda pc
    cmp #<__PROT__
    lda pc+1
    sbc #>__PROT__
    bcc @ok
    lda #<__RAMTOP__
    cmp pc
    lda #>__RAMTOP__
    sbc pc+1
    bcs @bad
@ok:
    pla
    rts
@bad:
    jsr fail
    .byte "PROT",0

; emitrel: VAL = branch target; emit offset relative to PC+1
emitrel:
    lda pass
    cmp #2
    beq @calc
    lda #0
    jmp emit
@calc:
    sec                     ; offset = VAL - PC - 1
    lda val
    sbc pc
    sta t0
    lda val+1
    sbc pc+1
    sta t1
    dec t0
    lda t0
    cmp #$FF
    bne @sx
    dec t1
@sx:
    lda t0                  ; fits if T1 is the sign extension of T0
    asl a
    lda #0
    adc #$FF                ; C=1 (negative) -> 0, else $FF
    eor #$FF                ; negative -> $FF, else 0
    cmp t1
    beq @ok
    jmp err_range
@ok:
    lda t0
    jmp emit

; ---- directives ----------------------------------------------------------

fwderr:
    jsr fail
    .byte "FWD REF",0

d_org:
    jsr eval
    lda fwd
    bne fwderr
    lda val
    sta pc
    lda val+1
    sta pc+1
    lda orgseen
    bne @done
    lda #1
    sta orgseen
    lda val
    sta runaddr
    lda val+1
    sta runaddr+1
@done:
    jmp chkend

d_equ:
    lda lblp+1
    bne @haslbl
    jmp syntax
@haslbl:
    jsr eval
    lda fwd
    bne fwderr
    ldy #8
    lda val
    sta (lblp),y
    iny
    lda val+1
    sta (lblp),y
    jmp chkend

d_res:
    jsr eval
    lda fwd
    bne fwderr
    lda val
    sta cnt2
    lda val+1
    sta cnt2+1
.if OPT_RESFILL
    jsr skipsp
    cmp #','
    beq @fill
.endif
    clc
    lda pc
    adc cnt2
    sta pc
    lda pc+1
    adc cnt2+1
    sta pc+1
    jmp chkend
.if OPT_RESFILL
@fill:
    inc cur
    jsr eval
    jsr chkbyte
@floop:
    lda cnt2
    ora cnt2+1
    beq @end
    lda val
    jsr emit
    lda cnt2
    bne @d1
    dec cnt2+1
@d1:
    dec cnt2
    jmp @floop
@end:
    jmp chkend
.endif

d_end:
    lda #1
    sta endflag
    rts

d_p02:
    lda #0
    sta cpu
    rts

d_pc02:
    lda #1
    sta cpu
    rts

d_byte:
@item:
    jsr skipsp
    cmp #$22                ; double quote
    beq @str
    jsr eval
    jsr chkbyte
    lda val
    jsr emit
    jmp @next
@str:
    inc cur
@sloop:
    jsr peek
    beq @syn
    inc cur
    cmp #$22
    beq @next
    jsr emit
    jmp @sloop
@next:
    jsr skipsp
    cmp #','
    bne @end
    inc cur
    jmp @item
@end:
    jmp chkend
@syn:
    jmp syntax

d_asciiz:
    jsr d_byte
    lda #0
    jmp emit

d_word:
@loop:
    jsr eval
    lda val
    jsr emit
    lda val+1
    jsr emit
    jsr skipsp
    cmp #','
    bne @end
    inc cur
    jmp @loop
@end:
    jmp chkend

; ---- instructions --------------------------------------------------------

domnem:
.if OPT_ROCKWELL
    lda tok+4
    bne @norm
    lda tok+3               ; RMBn/SMBn/BBRn/BBSn ?
    sec
    sbc #'0'
    cmp #8
    bcs @norm
    sta t2
    ldx #0
@rk:
    lda rktab,x
    cmp tok
    bne @rn
    lda rktab+1,x
    cmp tok+1
    bne @rn
    lda rktab+2,x
    cmp tok+2
    bne @rn
    lda cpu
    beq @norm
    lda t2
    asl a
    asl a
    asl a
    asl a
    clc
    adc rktab+3,x
    sta opc
    jmp rockwell
@rn:
    inx
    inx
    inx
    inx
    cpx #16
    bne @rk
.endif
@norm:
    jsr findmnem
    jsr parseop
    jsr pickmode
    lda opc
    jsr emit
    ldx mode
    lda modelen,x           ; operand bytes (3 = relative branch)
    beq @done
    cmp #3
    beq @rel
    pha
    cmp #1
    bne @lo
    jsr chkbyte             ; one byte operands must fit a byte
@lo:
    lda val
    jsr emit
    pla
    cmp #2
    bne @done
    lda val+1
    jsr emit
@done:
    jmp chkend
@rel:
    jsr emitrel
    jmp chkend

.if OPT_ROCKWELL
rockwell:
    lda opc
    jsr emit
    jsr eval
    jsr chkbyte
    lda val
    jsr emit
    lda opc
    and #$0F
    cmp #$0F
    bne @done
    jsr skipsp
    cmp #','
    bne @syn
    inc cur
    jsr eval
    jsr emitrel
@done:
    jmp chkend
@syn:
    jmp syntax

.endif

; findmnem: look TOK up in the opcode stream; MP -> its (mode, opcode) pairs
findmnem:
    lda #<ops
    sta mp
    lda #>ops
    sta mp+1
@next:
    ldy #0
    lda (mp),y
    beq @fail
    cmp tok
    bne @skip
    iny
    lda (mp),y
    cmp tok+1
    bne @skip
    iny
    lda (mp),y
    cmp tok+2
    bne @skip
    lda tok+3
    bne @skip
    lda #3
    bne addmp
@skip:
    ldy #3                  ; step over the name and all its pairs
@pair:
    lda (mp),y
    iny
    iny
    asl a                   ; bit 7 = last pair
    bcc @pair
    tya
    jsr addmp
    jmp @next
@fail:
    jsr fail
    .byte "OPT",0

addmp:
    clc
    adc mp
    sta mp
    bcc @r
    inc mp+1
@r:
    rts

; parseop: parse operand -> FORM, VAL, FWD
parseop:
    jsr skipsp
    cmp #0
    beq @none
    cmp #';'
    beq @none
    cmp #'#'
    beq @imm
    cmp #'('
    beq @ind
    cmp #'A'
    bne @dir
    ldx cur
    lda linebuf+1,x
    jsr isident
    bcs @dir
    inc cur                 ; accumulator
@none:
    lda #F_NONE
    beq @set
@imm:
    inc cur
    jsr eval
    lda #F_IMM
    bne @set
@ind:
    inc cur
    jsr eval
    jsr skipsp
    cmp #','
    beq @inx
    cmp #')'
    bne @syn
    inc cur
    jsr skipsp
    cmp #','
    bne @ind1
    inc cur
    jsr skipsp
    cmp #'Y'
    bne @syn
    inc cur
    lda #F_INDY
    bne @set
@ind1:
    lda #F_IND
    bne @set
@inx:
    inc cur
    jsr skipsp
    cmp #'X'
    bne @syn
    inc cur
    jsr skipsp
    cmp #')'
    bne @syn
    inc cur
    lda #F_INX
    bne @set
@dir:
    jsr eval
    jsr skipsp
    cmp #','
    beq @idx
    lda #F_DIR
    bne @set
@idx:
    inc cur
    jsr skipsp
    ldx #F_DIRX
    cmp #'X'
    beq @idxok
    ldx #F_DIRY
    cmp #'Y'
    bne @syn
@idxok:
    inc cur
    txa
@set:
    sta form
    rts
@syn:
    jmp syntax

; pickmode: choose opcode for MN + FORM -> OPC, MODE
pickmode:
    lda #0
    sta t0                  ; t0 = operand usable as zero page
    lda val+1
    bne @zdone
    lda form
    cmp #F_INDY
    bcs @zok                ; indirect forms: forward refs count as zp
    lda fwd
    bne @zdone
@zok:
    inc t0
@zdone:
    lda form
    asl a
    asl a
    tax
@try:
    ldy forms,x
    cpy #$FF
    beq @fail
    stx t1
    tya
    bpl @go
    ldx t0
    beq @next
@go:
    and #$7F
    sta mode
    jsr findop
    bcs @found
@next:
    ldx t1
    inx
    jmp @try
@found:
    sta opc
    rts
@fail:
    jsr fail
    .byte "MODE",0

; findop: find MODE for the current mnemonic (honouring CPU).
; C=1 and A = opcode if found
findop:
    ldy #0
@loop:
    lda (mp),y
    tax
    and #$0F
    cmp mode
    bne @next
    txa
    and #$40
    beq @ok
    lda cpu
    beq @next
@ok:
    iny
    lda (mp),y
    sec
    rts
@next:
    txa
    bmi @none
    iny
    iny
    bne @loop
@none:
    clc
    rts
