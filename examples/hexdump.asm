; HEXDUMP - prints a table of bytes as hex, with a reusable PRHEX routine
ECHO    = $FFEF
COUNT   = 5
        .ORG $0300
START:  LDX #0
NEXT:   LDA TABLE,X
        JSR PRHEX
        LDA #$A0            ; space
        JSR ECHO
        INX
        CPX #COUNT
        BNE NEXT
        LDA #$8D
        JSR ECHO
        RTS

PRHEX:  PHA
        LSR A
        LSR A
        LSR A
        LSR A
        JSR NIB
        PLA
        AND #$0F
NIB:    ORA #'0'
        CMP #'9'+1
        BCC OUT
        ADC #6
OUT:    ORA #$80
        JMP ECHO

TABLE:  .BYTE $12,$AB,$FF,$00,$7E
