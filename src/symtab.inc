; ---------------------------------------------------------------------------
; symtab.inc -- symbol table.  Entry: 8 name bytes, value lo/hi, flag
; (flag <> 0 once the symbol has been defined in the current pass).
; ---------------------------------------------------------------------------

; symfind: look up TOK.  C=1 and PTR -> entry if found; otherwise C=0 and
; PTR -> the end marker (a zero first name byte)
symfind:
    lda #<symtab
    sta ptr
    lda #>symtab
    sta ptr+1
@next:
    ldy #0
    lda (ptr),y
    beq @none
    ldy #7
@c:
    lda tok,y
    cmp (ptr),y
    bne @adv
    dey
    bpl @c
    sec
    rts
@adv:
    clc
    lda ptr
    adc #SYMSIZE
    sta ptr
    bcc @next
    inc ptr+1
    bne @next
@none:
    clc
    rts

; symadd: append TOK at PTR (the end marker position); PTR -> new entry
symadd:
    lda ptr+1
    cmp #>SYMLIM
    bcc @ok
    bne @full
    lda ptr
    cmp #<SYMLIM
    bcs @full
@ok:
    ldy #7
@c:
    lda tok,y
    sta (ptr),y
    dey
    bpl @c
    lda #0                  ; value, flag and the next end marker
    ldy #8
@z:
    sta (ptr),y
    iny
    cpy #SYMSIZE+1
    bne @z
    rts
@full:
    jmp err_full

; symdef: define TOK with value VAL.  PTR -> entry on return.
symdef:
    jsr symfind
    bcs @have
    jsr symadd
@have:
    ldy #10
    lda (ptr),y
    bne @dup
    lda #1
    sta (ptr),y
    ldy #8
    lda val
    sta (ptr),y
    iny
    lda val+1
    sta (ptr),y
    rts
@dup:
    jsr fail
    .byte "DUP",0

; symval: VAL = value of TOK, sets FWD when not yet defined at this point
symval:
    jsr symfind
    bcc @undef
    ldy #10
    lda (ptr),y
    bne @def
    lda #1
    sta fwd
@def:
    ldy #8
    lda (ptr),y
    sta val
    iny
    lda (ptr),y
    sta val+1
    rts
@undef:
    lda pass
    cmp #2
    beq @err
    lda #1
    sta fwd
    lda #0
    sta val
    sta val+1
    rts
@err:
    jsr fail
    .byte "UDF",0

; clrflags: mark all symbols "not yet defined" (start of pass 2)
clrflags:
    lda #<symtab
    sta ptr
    lda #>symtab
    sta ptr+1
@loop:
    ldy #0
    lda (ptr),y
    beq @done
    ldy #10
    lda #0
    sta (ptr),y
    clc
    lda ptr
    adc #SYMSIZE
    sta ptr
    bcc @loop
    inc ptr+1
    bne @loop
@done:
    rts
