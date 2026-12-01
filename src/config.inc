; ---------------------------------------------------------------------------
; config.inc -- build-time configuration
; Any of the optional values can be overridden on the ca65 command line,
; e.g.  make CA65FLAGS="-D SYMMAX=128 -D RUBOUT_UNDERSCORE=0"
; (use decimal values with -D)
; ---------------------------------------------------------------------------

; ---- version, shown on the start-up / ? screen ----
.define VERSION "1.0"

; ---- Apple-1 hardware / monitor ----
.ifndef KBD
KBD     = $D010             ; keyboard data
.endif
.ifndef KBDCR
KBDCR   = $D011             ; keyboard control (bit 7 = key ready)
.endif
.ifndef DSP
DSP     = $D012             ; display (bit 7 = busy)
.endif
.ifndef WOZMON
WOZMON  = $FF00             ; where menu option X jumps to
.endif

; ---- assembler defaults ----
.ifndef DEFAULT_PC
DEFAULT_PC = $0300          ; assembly address when no .ORG is given
.endif
.ifndef SYMMAX
SYMMAX  = 256               ; symbol table capacity (11 bytes each)
.endif
.ifndef RUBOUT_UNDERSCORE
RUBOUT_UNDERSCORE = 1       ; 1: '_' also acts as backspace (Woz convention)
.endif

; ---- optional features (1 = include).  The defaults keep the image <= 4096
; bytes (a 4K ROM).  Turn them on with  make FEATURES="SYMLIST ROCKWELL ..."
; (and IMGSIZE=0x2000 for an 8K image) if you have room.
.ifndef OPT_ROCKWELL
OPT_ROCKWELL = 0            ; RMBn / SMBn / BBRn / BBSn bit instructions
.endif
.ifndef OPT_LOGIC
OPT_LOGIC = 0               ; expression operators  &  |  ^
.endif
.ifndef OPT_RESFILL
OPT_RESFILL = 0             ; .RES n,fill
.endif
.ifndef OPT_STARORG
OPT_STARORG = 0             ; * = address  (use .ORG otherwise)
.endif
.ifndef OPT_BINARY
OPT_BINARY = 0              ; %1010 binary numbers
.endif
.ifndef OPT_ERRLINE
OPT_ERRLINE = 0             ; errors also show the offending source line
.endif
.ifndef OPT_SYMLIST
OPT_SYMLIST = 1             ; T command: list the symbol table
.endif

LINEMAX = 78                ; longest input line
SYMSIZE = 11                ; 8 name + 2 value + 1 flag

; ---- ASCII ----
CR      = $0D
LF      = $0A
ESC     = $1B

; ---- addressing modes (index into opcode tables) ----
M_IMP   = 0
M_ACC   = 1
M_IMM   = 2
M_ZP    = 3
M_ZPX   = 4
M_ZPY   = 5
M_ABS   = 6
M_ABX   = 7
M_ABY   = 8
M_IND   = 9                 ; (abs)
M_INX   = 10                ; (zp,X)
M_INY   = 11                ; (zp),Y
M_REL   = 12
M_IZP   = 13                ; (zp)      65C02
M_IAX   = 14                ; (abs,X)   65C02

; ---- operand syntax forms ----
F_NONE  = 0
F_IMM   = 1
F_DIR   = 2
F_DIRX  = 3
F_DIRY  = 4
F_INDY  = 5                 ; (e),Y
F_INX   = 6                 ; (e,X)
F_IND   = 7                 ; (e)

; ---- directive numbers ----
D_ORG   = 0
D_BYTE  = 1
D_WORD  = 2
D_RES   = 3
D_EQU   = 4
D_END   = 5
D_ASCIIZ = 6
D_P02   = 7
D_PC02  = 8

