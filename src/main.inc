; ---------------------------------------------------------------------------
; main.inc -- start-up, command prompt, assemble driver, run, save, load
; ---------------------------------------------------------------------------
coldstart:
    jsr init
    jsr clearsrc
    jmp help

warmstart:
    jsr init
    jsr adopt
    jmp help

init:
    cld
    tsx
    stx stksave
    lda #0
    sta asmact
    sta symtab              ; empty symbol table
    rts

; clearsrc: empty source, symbol table and default run address
clearsrc:
    lda #<srcbuf
    sta srcend
    lda #>srcbuf
    sta srcend+1
    lda #<DEFAULT_PC
    sta runaddr
    lda #>DEFAULT_PC
    sta runaddr+1
    ldy #0
    tya
    sta (srcend),y
    rts

; adopt: look for source text at SRCBUF that was put there from outside
; (the S)AVE hex pasted into Wozmon).  If it is valid source text it becomes
; the current source.  Otherwise the existing source is kept when SRCEND is
; sane, else everything is cleared.
adopt:
    lda #<srcbuf
    sta sa
    lda #>srcbuf
    sta sa+1
    jsr chktext
    bcc @bad
    lda ptr
    sta srcend
    lda ptr+1
    sta srcend+1
    rts
@bad:
    lda srcend+1            ; SRCEND inside SRCBUF..RAMTOP (by page)?
    cmp #>srcbuf
    bcc clearsrc
    cmp #>__RAMTOP__+1
    bcs clearsrc
    ldy #0
    lda (srcend),y          ; and points at a $00 ?
    bne clearsrc
    rts                     ; keep what we had

; chktext: is there valid source text at SA?  Valid = CR, TAB and printable
; characters ended by a $00, and the last line complete.  C=1 if valid and
; PTR -> the $00.  Uses PTR and LHS.
chktext:
    lda sa
    sta ptr
    lda sa+1
    sta ptr+1
    ldy #0
@scan:
    lda (ptr),y
    beq @end
    cmp #CR
    beq @next
    cmp #9
    beq @next
    cmp #' '
    bcc @bad
    cmp #$7F
    bcs @bad
@next:
    inc ptr
    bne @scan
    inc ptr+1
    bne @scan
@bad:
    clc
    rts
@end:
    lda ptr                 ; empty text is not valid
    cmp sa
    bne @last
    lda ptr+1
    cmp sa+1
    beq @bad
@last:
    sec                     ; the byte before the $00 must be a CR
    lda ptr
    sbc #1
    sta lhs
    lda ptr+1
    sbc #0
    sta lhs+1
    lda (lhs),y
    cmp #CR
    bne @bad
    sec
    rts

; ---- command prompt ---------------------------------------------------------
help:
    jsr puts
    .byte CR,"A1ASM V",VERSION,CR
    .byte "A)DD R)EPL D)EL L)IST N)EW",CR
    .byte "M)AKE G)O "
.if OPT_SYMLIST
    .byte "T)ABLE "
.endif
    .byte "S)AVE P)ASTE X)IT",CR,0

menu:
    ldx stksave
    txs
    lda #'>'
    jsr putc
    jsr getline
    lda linebuf
    beq menu
    ldx #1
    stx cur
    ldx #0
@find:
    cmp cmdtab,x
    beq @go
    inx
    inx
    inx
    cpx #NCMD*3
    bne @find
    jmp ed_err
@go:
    lda cmdtab+2,x          ; push address-1 and RTS to it
    pha
    lda cmdtab+1,x
    pha
    rts

exit:
    lda #>restart           ; show the warm start address
    jsr prhex
    lda #<restart
    jsr prhex
    jmp WOZMON

; prwd: print the zero page word at ZP address X as 4 hex digits
prwd:
    lda 1,x
    jsr prhex
    lda 0,x
    jmp prhex

; ---- assemble ---------------------------------------------------------------
assemble:
    lda #0
    sta symtab              ; empty symbol table
    lda #1
    sta asmact
    sta pass
    jsr dopass
    lda #2
    sta pass
    jsr clrflags
    jsr dopass
    lda #0
    sta asmact
    ldx #runaddr            ; "ENTRY-END"
    jsr prwd
    lda #'-'
    jsr putc
    ldx #pc
    jsr prwd
    jsr crlf
    jmp menu

; ---- run ---------------------------------------------------------------------
run:                        ; G [address]
    jsr skipsp
    cmp #0
    beq @go
    lda #2
    sta pass
    jsr eval
    jsr chkend
    lda val
    sta runaddr
    lda val+1
    sta runaddr+1
@go:
    cld
    jsr dojmp
    jmp menu
dojmp:
    jmp (runaddr)

; ---- save: dump source as Wozmon style hex ---------------------------------
save:
    lda #<srcbuf
    sta ptr
    lda #>srcbuf
    sta ptr+1
@line:
    jsr crlf
    ldx #ptr
    jsr prwd
    lda #':'
    jsr putc
    ldx #8
@byte:
    lda #' '
    jsr putc
    ldy #0
    lda (ptr),y
    pha
    jsr prhex
    pla
    beq @done               ; the $00 terminator was the last byte
    inc ptr
    bne @n2
    inc ptr+1
@n2:
    dex
    bne @byte
    beq @line
@done:
    jsr crlf
    jmp menu

; ---- load: accept pasted hex ------------------------------------------------
; The data is staged in free memory above the current source, checked, and
; only then moved down over the old source.  A bad paste changes nothing.
load:
    lda #16
    sta radix
    jsr getline
    tya
    bne @init
    jsr puts                ; nothing pasted: keep the source
    .byte "NO DATA",CR,0
    jmp menu
@init:
    clc
    lda srcend
    adc #1
    sta sa
    sta ptr2
    lda srcend+1
    adc #0
    sta sa+1
    sta ptr2+1
    bne @proc
@line:
    jsr getline
    tya
    beq @fin
@proc:
    lda #0
    sta t0
    sta t1
    tax
@ch:
    lda linebuf,x
    beq @eol
    inx
    cmp #':'
    beq @colon
    cmp #' '
    beq @sep
    cmp #9
    beq @sep
    jsr getdigit
    bcc @bad                ; not a hex dump
    sta lhs
    lda t0
    asl a
    asl a
    asl a
    asl a
    ora lhs
    sta t0
    inc t1
    bne @ch
@colon:                     ; an address: ignored
    lda #0
    sta t0
    sta t1
    beq @ch
@sep:
    jsr flush
    jmp @ch
@eol:
    jsr flush
    jmp @line
@bad:
    jmp hexbad
@fin:
    sec                     ; DA -> last staged byte, must be the $00
    lda ptr2
    sbc #1
    sta da
    lda ptr2+1
    sbc #0
    sta da+1
    jsr chktext
    bcc @notext
    lda ptr                 ; the first $00 must be that one
    cmp da
    bne @notext
    lda ptr+1
    cmp da+1
    beq @move
@notext:
    jsr fail
    .byte "TEXT",0
@move:
    lda #<srcbuf
    sta ptr
    lda #>srcbuf
    sta ptr+1
@copy:
    ldy #0
    lda (sa),y
    sta (ptr),y
    lda sa
    cmp da
    bne @adv
    lda sa+1
    cmp da+1
    beq @done
@adv:
    inc sa
    bne @a1
    inc sa+1
@a1:
    inc ptr
    bne @copy
    inc ptr+1
    bne @copy
@done:
    lda ptr
    sta srcend
    lda ptr+1
    sta srcend+1
    jsr puts
    .byte "OK",CR,0
    jmp menu

; flush: store the pending hex byte (T0, T1 = digit count) if there is one
flush:
    lda t1
    beq @ret
    cmp #2
    bne hexbad              ; bytes are exactly two digits
    lda ptr2
    cmp #<__RAMTOP__
    lda ptr2+1
    sbc #>__RAMTOP__
    bcs @full
    ldy #0
    lda t0
    sta (ptr2),y
    inc ptr2
    bne @clr
    inc ptr2+1
@clr:
    lda #0
    sta t0
    sta t1
@ret:
    rts
@full:
    jmp err_full
hexbad:
    jsr fail
    .byte "HEX",0

; ---- error reporting --------------------------------------------------------
; Errors are raised with  JSR FAIL  followed by the message text and a $00.
; FAIL never returns: it resets the stack and goes back to the prompt.
err_full:
    jsr fail
    .byte "FULL",0
err_range:
    jsr fail
    .byte "RANGE",0

fail:
    jsr puts
    .byte CR,"** ",0
    pla                     ; the message follows the JSR
    sta ps
    pla
    sta ps+1
    ldx stksave
    txs
    jsr prstr
    lda asmact
    beq @end
    jsr puts
    .byte " LINE ",0
    lda lineno
    sta val
    lda lineno+1
    sta val+1
    jsr prdec
    jsr crlf
.if OPT_ERRLINE
    ldy #0
@text:
    lda linebuf,y
    beq @tdone
    cmp #9
    bne @tput
    lda #' '
@tput:
    jsr putc
    iny
    bne @text
@tdone:
.endif
    lda #0
    sta asmact
@end:
    jsr crlf
    jmp menu
