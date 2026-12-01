; ---------------------------------------------------------------------------
; expr.inc -- lexing helpers and expression evaluator
; Expressions are evaluated strictly left to right:  + - & | ^
; Terms: decimal, $hex, %binary, 'c', symbol, *  (current PC)
; Prefix operators (bind to the next term): <  >  -
; ---------------------------------------------------------------------------

peek:
    ldx cur
    lda linebuf,x
    rts

; skipsp: skip blanks, return next char in A (not consumed)
skipsp:
    ldx cur
@loop:
    lda linebuf,x
    cmp #' '
    beq @skip
    cmp #9
    bne @done
@skip:
    inx
    bne @loop
@done:
    stx cur
    rts

; isalpha: C=1 if A is A-Z or _        isident: also digits
isalpha:
    cmp #'_'
    beq @yes
    cmp #'A'
    bcc @no
    cmp #'Z'+1
    bcc @yes
@no:
    clc
    rts
@yes:
    sec
    rts

isident:
    cmp #'0'
    bcc @no
    cmp #'9'+1
    bcc @yes
    jmp isalpha
@no:
    clc
    rts
@yes:
    sec
    rts

; getword: read identifier at CUR into TOK (8 chars, zero padded).
; Returns A = length (Z set if none; first char must not be a digit).
getword:
    lda #0
    ldy #7
@clr:
    sta tok,y
    dey
    bpl @clr
    ldx cur
    iny                     ; Y = 0
    lda linebuf,x
    jsr isalpha
    bcc @out
@loop:
    lda linebuf,x
    jsr isident
    bcc @out
    cpy #8
    bcs @skip
    sta tok,y
@skip:
    iny
    inx
    bne @loop
@out:
    stx cur
    tya
    rts

; getdigit: A = char -> C=1 and A = value if a digit of base RADIX
getdigit:
    cmp #'0'
    bcc @no
    cmp #'9'+1
    bcc @num
    cmp #'A'
    bcc @no
    cmp #'F'+1
    bcs @no
    sbc #'A'-11             ; carry is clear here
    jmp @chk
@num:
    sbc #'0'-1              ; carry is clear here
@chk:
    cmp radix
    bcc @yes
@no:
    clc
    rts
@yes:
    sec
    rts

; muladd: VAL = VAL * RADIX + A
muladd:
    pha
    lda val
    sta t0
    lda val+1
    sta t1
    lda #0
    sta val
    sta val+1
    ldx radix
@loop:
    clc
    lda val
    adc t0
    sta val
    lda val+1
    adc t1
    sta val+1
    dex
    bne @loop
    pla
    clc
    adc val
    sta val
    bcc @done
    inc val+1
@done:
    rts

; parsenum: parse digits of base RADIX at CUR into VAL (at least one)
parsenum:
    lda #0
    sta val
    sta val+1
    sta cnt
@loop:
    jsr peek
    jsr getdigit
    bcc @end
    jsr muladd
    inc cur
    inc cnt
    jmp @loop
@end:
    lda cnt
    beq syntax
    rts

syntax:
    jsr fail
    .byte "SN",0

; term: parse one term into VAL
term:
    jsr skipsp
    cmp #'<'
    bne @t1
    inc cur
    jsr term
    lda #0
    sta val+1
    rts
@t1:
    cmp #'>'
    bne @t2
    inc cur
    jsr term
    lda val+1
    sta val
    lda #0
    sta val+1
    rts
@t2:
    cmp #'-'
    bne @t3
    inc cur
    jsr term
    sec
    lda #0
    sbc val
    sta val
    lda #0
    sbc val+1
    sta val+1
    rts
@t3:
    cmp #'*'
    bne @t4
    inc cur
    lda pc
    sta val
    lda pc+1
    sta val+1
    rts
@t4:
    cmp #'$'
    bne @t5
    inc cur
    lda #16
    bne @num
@t5:
.if OPT_BINARY
    cmp #'%'
    bne @t6
    inc cur
    lda #2
    bne @num
.endif
@t6:
    cmp #$27                ; single quote
    bne @t7
    inc cur
    jsr peek
    beq syntax
    sta val
    lda #0
    sta val+1
    inc cur
    jsr peek
    cmp #$27
    bne @ret
    inc cur
@ret:
    rts
@t7:
    cmp #'0'
    bcc @t8
    cmp #'9'+1
    bcs @t8
    lda #10
@num:
    sta radix
    jmp parsenum
@t8:
    jsr isalpha
    bcs @sym
    jmp syntax
@sym:
    jsr getword
    jmp symval

; eval: evaluate an expression at CUR into VAL; FWD set if it used a
; symbol that is not defined yet
eval:
    lda #0
    sta fwd
    jsr term
@loop:
    jsr skipsp
    cmp #'+'
    beq @op
    cmp #'-'
    beq @op
.if OPT_LOGIC
    cmp #'&'
    beq @op
    cmp #'|'
    beq @op
    cmp #'^'
    beq @op
.endif
    rts
@op:
    sta opchr
    inc cur
    lda val
    sta lhs
    lda val+1
    sta lhs+1
    jsr term
    lda opchr
    cmp #'+'
    bne @n1
    clc
    lda lhs
    adc val
    sta val
    lda lhs+1
    adc val+1
    sta val+1
    jmp @loop
@n1:
.if OPT_LOGIC
    cmp #'-'
    bne @n2
.endif
    sec
    lda lhs
    sbc val
    sta val
    lda lhs+1
    sbc val+1
    sta val+1
    jmp @loop
.if OPT_LOGIC
@n2:
    cmp #'&'
    bne @n3
    lda lhs
    and val
    sta val
    lda lhs+1
    and val+1
    sta val+1
    jmp @loop
@n3:
    cmp #'|'
    bne @n4
    lda lhs
    ora val
    sta val
    lda lhs+1
    ora val+1
    sta val+1
    jmp @loop
@n4:
    lda lhs
    eor val
    sta val
    lda lhs+1
    eor val+1
    sta val+1
    jmp @loop
.endif
