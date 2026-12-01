; ---------------------------------------------------------------------------
; io.inc -- console I/O and number printing (self-contained, no monitor calls)
; ---------------------------------------------------------------------------

; putc: print A.  Preserves A, X, Y.
putc:
    pha
    ora #$80
@wait:
    bit DSP
    bmi @wait
    sta DSP
    pla
    rts

crlf:
    lda #CR
    jmp putc

; puts: print the zero-terminated string that follows the JSR
puts:
    pla
    sta ps
    pla
    sta ps+1
    jsr prstr
    lda ps+1
    pha
    lda ps
    pha
    rts

; prstr: print the string after the byte PS points to; PS ends at its $00
prstr:
    ldy #0
@next:
    inc ps
    bne @fetch
    inc ps+1
@fetch:
    lda (ps),y
    beq @done
    jsr putc
    jmp @next
@done:
    rts

; prhex: print A as two hex digits.  Preserves X, Y.
prhex:
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    jsr prnib
    pla
    and #$0F
prnib:
    ora #'0'
    cmp #'9'+1
    bcc @out
    adc #6
@out:
    jmp putc

; prdec: print VAL as four decimal digits (0-9999)
prdec:
    ldy #0
@digit:
    ldx #'0'
@sub:
    sec
    lda val
    sbc p10,y
    pha
    lda val+1
    sbc p10+1,y
    bcc @got
    sta val+1
    pla
    sta val
    inx
    bne @sub
@got:
    pla
    txa
    jsr putc
    iny
    iny
    cpy #8
    bne @digit
    rts

; prlineno: print LINENO (3 digits, zero padded) and a space
prlineno:
    lda lineno
    sta val
    lda lineno+1
    sta val+1
    jsr prdec
    lda #' '
    jmp putc

; getc: wait for a key, return it in A (bit 7 stripped)
getc:
    lda KBDCR
    bpl getc
    lda KBD
    and #$7F
    rts

; getkey: getc with lower case folded to upper case
getkey:
    jsr getc
    cmp #'a'
    bcc @ret
    cmp #'z'+1
    bcs @ret
    and #$DF
@ret:
    rts

; getline: edit a line into LINEBUF (zero terminated, upper-cased, echoed).
; Returns Y = length, CUR = 0.  ESC aborts the line (empty, ESCF = 1).
; TAB is stored as $09 and echoed as spaces to the next multiple of 8.
getline:
    ldy #0
    sty escf
    sty t0                  ; display column (for TAB stops)
@key:
    jsr getkey
    cmp #CR
    beq @eol
    cmp #ESC
    beq @esc
    cmp #$08
    beq @bs
    cmp #$7F
    beq @bs
.if RUBOUT_UNDERSCORE
    cmp #'_'
    beq @bs
.endif
    cmp #9
    beq @ok
    cmp #' '                ; other control characters (LF ...) are ignored
    bcc @key
@ok:
    cpy #LINEMAX
    bcs @key
    sta linebuf,y
    iny
    cmp #9
    beq @tab
    jsr putc
    inc t0
    jmp @key
@tab:                       ; a TAB is stored as one byte but echoed as
    lda #' '                ; spaces up to the next multiple of 8
    jsr putc
    inc t0
    lda t0
    and #7
    bne @tab
    beq @key
@bs:
    tya
    beq @key
    dey
    dec t0
    lda #'_'
    jsr putc
    jmp @key
@esc:
    lda #1
    sta escf
    lda #$5C                ; backslash, like Wozmon
    jsr putc
    ldy #0
@eol:
    lda #0
    sta linebuf,y
    sta cur
    jsr crlf
    rts
