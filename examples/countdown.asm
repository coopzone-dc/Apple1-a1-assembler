; COUNTDOWN - prints 9876543210
ECHO    = $FFEF
        .ORG $0300
START:  LDX #9
LOOP:   TXA
        CLC
        ADC #'0'
        ORA #$80
        JSR ECHO
        DEX
        BPL LOOP
        LDA #$8D
        JSR ECHO
        RTS
