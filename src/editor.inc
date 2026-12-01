; ---------------------------------------------------------------------------
; editor.inc -- line editor commands (dispatched from the main prompt).
; Source is CR-terminated lines in SRCBUF, ended by a $00 byte (at SRCEND).
; Line numbers are 1 based positions.
; ---------------------------------------------------------------------------
; setline: LINENO = VAL
setline:
    lda val
    sta lineno
    lda val+1
    sta lineno+1
    rts

ed_err:
    lda #'?'
    jsr putc
    jsr crlf
    jmp menu

; A [n]: add lines before line n, or at the end if no (valid) number is given
ed_add:
    jsr getnum
    bcc @end
    jsr setline
    jsr findline
    bcs @go
@end:
    lda #$FF                ; walk all lines: VAL = $FFFF - count
    sta val
    sta val+1
    jsr findline            ; PTR = end of text
    sec
    lda #0                  ; LINENO = count + 1 = -VAL
    sbc val
    sta lineno
    lda #0
    sbc val+1
    sta lineno+1
@go:
    jsr inputmode
    jmp menu

; R n: replace line n ('.' or ESC keeps the old line)
ed_repl:
    jsr getnum
    bcc @err
    jsr setline
    jsr findline
    bcc @err
    lda ptr
    sta ptr2                ; PTR2 = start of old line
    lda ptr+1
    sta ptr2+1
    jsr prlineno            ; show the old line (PTR -> its end)
    jsr prline
    jsr prlineno
    jsr getline
    jsr lineend
    bcs @done
    lda #CR
    sta linebuf,y
    iny
    sty len
    jsr splice
@done:
    jmp menu
@err:
    jmp ed_err

; D n [m]: delete lines n..m (m defaults to n)
ed_del:
    jsr getnum
    bcc @err
    jsr setline
    jsr getnum              ; VAL keeps n when there is no m
    inc val                 ; m+1
    bne @m1
    inc val+1
@m1:
    lda val
    sta argm
    lda val+1
    sta argm+1
    lda lineno
    sta val
    lda lineno+1
    sta val+1
    jsr findline
    bcc @err
    lda ptr
    sta ptr2                ; PTR2 = start
    lda ptr+1
    sta ptr2+1
    lda argm
    sta val
    lda argm+1
    sta val+1
    jsr findline            ; PTR = start of line m+1 (or end of text)
    lda ptr
    cmp ptr2
    lda ptr+1
    sbc ptr2+1
    bcc @err              ; end < start
    lda #0
    sta len
    jsr splice
    jmp menu
@err:
    jmp ed_err

; L [n [m]]: list lines n..m
ed_list:
    lda #1
    sta val
    lda #0
    sta val+1
    jsr getnum              ; n (default 1)
    jsr setline
    lda #$FF
    sta val
    sta val+1
    jsr getnum              ; m (default 65535)
    lda val
    sta argm
    lda val+1
    sta argm+1
    lda lineno
    sta val
    lda lineno+1
    sta val+1
    jsr findline
    bcc @done
@loop:
    jsr prlineno
    jsr prline
    inc lineno
    bne @chk
    inc lineno+1
@chk:
    ldy #0
    lda (ptr),y
    beq @done
    lda argm
    cmp lineno
    lda argm+1
    sbc lineno+1
    bcs @loop
@done:
    jmp menu

; N: clear the source
ed_new:
    jsr clearsrc
    jmp menu

.if OPT_SYMLIST
; T: list the symbol table (from the last assembly): name and hex value
ed_syms:
    lda #<symtab
    sta ptr
    lda #>symtab
    sta ptr+1
@loop:
    ldy #0
    lda (ptr),y
    beq @done
@name:
    lda (ptr),y
    bne @ch
    lda #' '
@ch:
    jsr putc
    iny
    cpy #8
    bne @name
    lda #' '
    jsr putc
    ldy #9                  ; value, high byte first
    lda (ptr),y
    jsr prhex
    dey
    lda (ptr),y
    jsr prhex
    jsr crlf
    clc
    lda ptr
    adc #SYMSIZE
    sta ptr
    bcc @loop
    inc ptr+1
    bne @loop
@done:
    jmp menu

.endif

; ---- helpers -------------------------------------------------------------

; getnum: parse an optional decimal number at CUR (spaces skipped).
; C=1 and VAL on success (VAL is untouched otherwise).
getnum:
    jsr skipsp
    cmp #'0'
    bcc @no
    cmp #'9'+1
    bcs @no
    lda #10
    sta radix
    jsr parsenum
    sec
    rts
@no:
    clc
    rts

; lineend: C=1 if the line just read is a lone '.' or was ended with ESC
lineend:
    lda escf
    bne @yes
    lda linebuf
    cmp #'.'
    bne @no
    lda linebuf+1
    bne @no
@yes:
    sec
    rts
@no:
    clc
    rts

; inputmode: read lines and insert them at PTR, numbering from LINENO.
; A line holding just '.' (or ESC) ends it; empty lines are inserted.
inputmode:
    jsr prlineno
    jsr getline
    jsr lineend
    bcs @done
    lda #CR
    sta linebuf,y
    iny
    sty len
    jsr insline
    inc lineno
    bne inputmode
    inc lineno+1
    bne inputmode
@done:
    rts

; skipline: advance PTR past the CR ending the line at PTR
skipline:
    ldy #0
@loop:
    lda (ptr),y
    iny
    cmp #CR
    bne @loop
    clc
    tya
    adc ptr
    sta ptr
    bcc @done
    inc ptr+1
@done:
    rts

; prline: print the line at PTR (TABs shown as spaces) and a newline,
; advance PTR to the next line
prline:
    ldy #0
    sty t0                  ; display column
@loop:
    lda (ptr),y
    cmp #CR
    beq @end
    cmp #9
    beq @tab
    jsr putc
    inc t0
    iny
    bne @loop
@tab:
    lda #' '
    jsr putc
    inc t0
    lda t0
    and #7
    bne @tab
    iny
    bne @loop
@end:
    jsr crlf
    jmp skipline

; findline: VAL = line number (1 based).  PTR = start of that line.
; C=1 if it exists, else C=0 and PTR = end of text (VAL = N - lines).
findline:
    lda #<srcbuf
    sta ptr
    lda #>srcbuf
    sta ptr+1
@loop:
    ldy #0
    lda (ptr),y
    beq @none
    sec
    lda val
    sbc #1
    sta val
    lda val+1
    sbc #0
    sta val+1
    ora val
    beq @found
    jsr skipline
    jmp @loop
@found:
    sec
    rts
@none:
    clc
    rts

; insline: insert the text in LINEBUF (LEN bytes incl. CR) at PTR
insline:
    lda ptr
    sta ptr2
    lda ptr+1
    sta ptr2+1

; splice: replace the text PTR2 (start) .. PTR (end) by the LEN bytes in
; LINEBUF (LEN = 0 deletes).  Afterwards PTR2 = PTR = end of the new text.
splice:
    clc
    lda ptr2                ; DA = where the tail will start
    adc len
    sta da
    lda ptr2+1
    adc #0
    sta da+1
    lda ptr                 ; SA = where it starts now
    sta sa
    lda ptr+1
    sta sa+1
    sec                     ; DL = DA - SA
    lda da
    sbc sa
    sta dl
    lda da+1
    sbc sa+1
    sta dl+1
    bcc @shrink
    ora dl
    beq @text               ; same size
    clc                     ; grow: move the tail up, last byte first
    lda srcend
    adc dl
    sta da
    lda srcend+1
    adc dl+1
    sta da+1
    lda #<__RAMTOP__
    cmp da
    lda #>__RAMTOP__
    sbc da+1
    bcc @full
    lda srcend
    sta sa
    lda srcend+1
    sta sa+1
    ldy #0
@up:
    lda (sa),y
    sta (da),y
    lda sa
    cmp ptr
    bne @dec
    lda sa+1
    cmp ptr+1
    beq @upend
@dec:
    lda sa
    bne @d1
    dec sa+1
@d1:
    dec sa
    lda da
    bne @d2
    dec da+1
@d2:
    dec da
    jmp @up
@upend:
    clc
    lda srcend
    adc dl
    sta srcend
    lda srcend+1
    adc dl+1
    sta srcend+1
    jmp @text
@shrink:                    ; move the tail down, first byte first
    ldy #0
@down:
    lda (sa),y
    sta (da),y
    beq @downend
    inc sa
    bne @s1
    inc sa+1
@s1:
    inc da
    bne @down
    inc da+1
    jmp @down
@downend:
    lda da
    sta srcend
    lda da+1
    sta srcend+1
@text:
    ldy #0
@copy:
    cpy len
    beq @done
    lda linebuf,y
    sta (ptr2),y
    iny
    bne @copy
@done:
    clc
    lda ptr2
    adc len
    sta ptr2
    sta ptr
    lda ptr2+1
    adc #0
    sta ptr2+1
    sta ptr+1
    rts
@full:
    jmp err_full
