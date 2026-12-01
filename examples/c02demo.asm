; 65C02 DEMO - needs .PC02
        .PC02
ECHO    = $FFEF
COUNT   = $40
        .ORG $0300
START:  STZ COUNT          ; 65C02: store zero
        LDX #5
AGAIN:  INC COUNT
        DEX
        BNE AGAIN
        LDA COUNT          ; =5
        CLC
        ADC #'0'
        ORA #$80
        JSR ECHO
        LDA #$8D
        JSR ECHO
        BRA DONE           ; 65C02: branch always
        NOP
DONE:   RTS
