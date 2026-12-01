; HELLO WORLD - prints through the Wozmon ECHO routine
ECHO    = $FFEF
        .ORG $0300
START:  LDX #0
LOOP:   LDA MSG,X
        BEQ DONE
        ORA #$80
        JSR ECHO
        INX
        BNE LOOP
DONE:   RTS
MSG:    .BYTE "HELLO, WORLD!",13,0
