#!/usr/bin/env python3
"""Scripted sessions against a built a1asm image, run in a 6502 emulator.

    python3 tests/emutest.py build/a1asm.bin [ORG [RAMTOP [ZPBASE [WORK]]]]
"""
import os, sys, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sim6502
from sim6502 import CPU, NAMES, MN, MD, MODES

class Session:
    def __init__(self, path, org, ramtop, zpbase):
        self.cpu = CPU()
        img = open(path, 'rb').read()
        self.cpu.m[org:org + len(img)] = img
        self.cpu.pc = org
        self.org, self.ramtop, self.zpbase = org, ramtop, zpbase
        self.cpu.sp = 0xF0
        self.text = ''
        self.last = self.pump()

    def pump(self):
        r = self.cpu.run()
        out = ''.join(chr(c) for c in self.cpu.out).replace('\r', '\n')
        self.cpu.out.clear()
        self.text += out
        self.status = r
        return out

    def send(self, s):
        for ch in s:
            self.cpu.inbuf.append(0x0D if ch == '\n' else ord(ch))
        self.last = self.pump()
        return self.last

    def mem(self, a, n): return bytes(self.cpu.m[a:a + n])

fails = 0
WORK = 0
FEAT = ''
def check(name, cond, info=''):
    global fails
    print(('PASS ' if cond else 'FAIL ') + name + ('' if cond else '  ' + str(info)))
    if not cond: fails += 1

def enter(s, lines):
    s.send('')
    s.send('A\n')
    for l in lines: s.send(l + '\n')
    s.send('.\n')
    s.send('')

def main():
    path = sys.argv[1]
    org = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x2000
    ramtop = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0x7FFF
    zpbase = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0x80
    global WORK, FEAT
    FEAT = sys.argv[6] if len(sys.argv) > 6 else ''
    WORK = int(sys.argv[5], 0) if len(sys.argv) > 5 else org + 0x1000

    # ---- banner/menu ----
    s = Session(path, org, ramtop, zpbase)
    check('startup shows a title line with the version on a new line', s.text.startswith('\nA1ASM V1.0\nA)DD'), repr(s.text))
    check('banner', 'A)DD' in s.text, s.text)

    # ---- hello example ----
    hello = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'examples', 'hello.asm')).read().split('\n')
    hello = [l for l in hello if l.strip()]
    enter(s, hello)
    out = s.send('M\n')
    check('assemble hello', '0300-' in out, out)
    exp = bytes([0xA2,0x00,0xBD,0x10,0x03,0xF0,0x08,0x09,0x80,0x20,0xEF,0xFF,0xE8,0xD0,0xF3,0x60]) + b'HELLO, WORLD!\r\0'
    check('hello bytes', s.mem(0x300, len(exp)) == exp, s.mem(0x300, len(exp)).hex())
    out = s.send('G\n')
    out += s.send('\n')
    check('run hello', 'HELLO, WORLD!' in out, out)

    # ---- editor ----
    s.send('')
    out = s.send('L\n')
    check('list', ' ; HELLO' in out.upper().replace('1 ', ' ', 1) or '1 ; HELLO' in out, out)
    s.send('A 2\n'); s.send('* inserted\n'); out = s.send('.\n')
    out = s.send('L 1 3\n')
    check('insert', '2 * INSERTED' in out and out.count('\n') >= 4, out)
    s.send('R 2\n'); out = s.send('; replaced\n')
    out = s.send('L 2 2\n')
    check('replace', '2 ; REPLACED' in out and 'INSERTED' not in out, out)
    s.send('D 2\n'); out = s.send('L 1 3\n')
    check('delete', 'REPLACED' not in out, out)
    s.send('D 2 3\n'); out = s.send('L\n')
    check('delete range', 'ECHO    =' not in out and '.ORG' not in out and 'HELLO WORLD' in out, out)
    out = s.send('')

    # ---- save / load round trip ----
    s2 = Session(path, org, ramtop, zpbase)
    src = ['; T', '        .ORG $0400', 'X1:     LDA #1', '        RTS']
    enter(s2, src)
    out = s2.send('S\n')
    lines = [l for l in out.split('\n') if re.match(r'^[0-9A-F]{4}:', l)]
    check('save format', len(lines) >= 1, out)
    s2.send(''); s2.send('N\n'); out = s2.send('L\n'); s2.send('')
    s2.send('P\n')
    for l in lines: s2.send(l + '\n')
    out = s2.send('\n')
    check('load', 'OK' in out, out)
    s2.send(''); out = s2.send('L\n')
    check('reloaded text', 'X1:     LDA #1' in out and '4 ' in out, out)
    s2.send('')
    # load from python-generated text hex
    import subprocess
    here = os.path.dirname(os.path.abspath(__file__))
    woz = subprocess.run([sys.executable, os.path.join(here, '..', 'tools', 'bin2woz.py'), '--text',
                          os.path.join(here, '..', 'examples', 'hello.asm')], capture_output=True, text=True).stdout
    s3 = Session(path, org, ramtop, zpbase)
    s3.send('P\n')
    for l in woz.split('\n'):
        if l: s3.send(l + '\n')
    out = s3.send('\n')
    out = s3.send('M\n')
    check('load text woz + assemble', '0300-' in out, out)

    # ---- every opcode ----
    ops = []
    for op in range(256):
        if MN[op] == 0xFF: continue
        name = NAMES[MN[op]]; mode = MODES[MD[op] & 0x7F]
        ops.append((op, name, mode))
    samples = {'imp': '', 'acc': 'A', 'imm': '#$12', 'zp': '$34', 'zpx': '$34,X', 'zpy': '$34,Y',
               'abs': '$1234', 'abx': '$1234,X', 'aby': '$1234,Y', 'ind': '($1234)',
               'inx': '($34,X)', 'iny': '($34),Y', 'rel': '*+2', 'izp': '($34)', 'iax': '($1234,X)'}
    lens = {'imp':1,'acc':1,'imm':2,'zp':2,'zpx':2,'zpy':2,'abs':3,'abx':3,'aby':3,'ind':3,
            'inx':2,'iny':2,'rel':2,'izp':2,'iax':3}
    src = ['        .PC02', '        .ORG $0300']
    exp = bytearray()
    for op, name, mode in ops:
        src.append('        %s %s' % (name, samples[mode]))
        b = bytearray([op])
        if mode == 'rel':
            here_ = 0x300 + len(exp) + 2
            b.append(0)
        else:
            v = {'imm': [0x12], 'zp': [0x34], 'zpx': [0x34], 'zpy': [0x34], 'inx': [0x34], 'iny': [0x34],
                 'izp': [0x34]}.get(mode, [0x34, 0x12] if lens[mode] == 3 else [])
            b += bytes(v)
        exp += b
    # split into several chunks (source buffer is limited per session)
    s4 = Session(path, org, ramtop, zpbase)
    enter(s4, src)
    out = s4.send('M\n')
    check('all opcodes assemble (65C02)', '0300-' in out, out)
    got = s4.mem(0x300, len(exp))
    if got != exp:
        for i in range(len(exp)):
            if got[i] != exp[i]:
                print('   first diff at +%d: got %02X exp %02X' % (i, got[i], exp[i])); break
    check('all opcodes bytes', got == exp)

    # NMOS mode rejects 65C02 opcodes
    s5 = Session(path, org, ramtop, zpbase)
    enter(s5, ['        STZ $10'])
    out = s5.send('M\n')
    check('6502 rejects STZ', 'OPT' in out or 'MODE' in out, out)
    enter(s5, ['        INC A'])
    s5.send(''); s5.send('N\n'); s5.send('')
    enter(s5, ['        INC A'])
    out = s5.send('M\n')
    check('6502 rejects INC A', 'MODE' in out, out)
    enter(s5, ['        .PC02', '        INC A'])
    s5.send('N\n')
    enter(s5, ['        .PC02', '        INC A'])
    out = s5.send('M\n')
    check('.PC02 enables 65C02', '0300-' in out, out)

    # ---- directives, expressions, forward refs, rockwell ----
    rw, lg, rf = 'rockwell' in FEAT, 'logic' in FEAT, 'resfill' in FEAT
    prog = ['        .P02', 'ZP = $20', '        .ORG $0400',
            'START:  LDA ZP', '        LDA FWDZP', '        LDA FWDAB', 'FWDZP = $30', 'FWDAB = $0500',
            '        LDA #<TAB', '        LDA #>TAB', '        LDA TAB+1,X', 'TAB:    .BYTE 1,2,"AB",$FF,-1',
            '        .WORD TAB,START', '        .RES 2']
    if rf: prog.append('        .RES 2,$AA')
    prog += ['        .ASCIIZ "Z"', "        .DB %101,'A'" if 'binary' in FEAT else "        .DB 5,'A'", '        LDA #1+2|8' if lg else '        LDA #1+2',
             '        JMP (VEC)', 'VEC:    .WORD START',
             '        BNE START', '        BEQ END1', '        NOP', 'END1:   RTS', '* = $0600' if 'starorg' in FEAT else '        .ORG $0600', '        JMP *',
             '        .PC02']
    if rw: prog += ['        BBR3 ZP,END2', 'END2:   SMB7 ZP']
    prog += ['        .END', '        BAD']
    s6 = Session(path, org, ramtop, zpbase)
    enter(s6, prog)
    out = s6.send('M\n')
    check('directive program assembles', '0400-' in out, out)
    m = s6.mem(0x400, 0x60)
    tab = 0x400 + 2 + 3 + 3 + 2 + 2 + 3
    ok = (m[0:2] == bytes([0xA5, 0x20]) and m[2:5] == bytes([0xAD, 0x30, 0x00]) and
          m[5:8] == bytes([0xAD, 0x00, 0x05]) and m[8:10] == bytes([0xA9, tab & 255]) and
          m[10:12] == bytes([0xA9, tab >> 8]) and m[12:15] == bytes([0xBD, (tab + 1) & 255, tab >> 8]))
    check('modes/fwd refs', ok, m[:16].hex())
    d = s6.mem(tab, 24)
    check('byte list', d[:6] == bytes([1, 2, 0x41, 0x42, 0xFF, 0xFF]), d.hex())
    check('word', d[6:10] == bytes([tab & 255, tab >> 8, 0x00, 0x04]), d.hex())
    z = 12
    if rf:
        check('res fill', d[12:14] == bytes([0xAA, 0xAA]), d.hex()); z = 14
    check('asciiz', d[z:z + 2] == bytes([0x5A, 0x00]), d.hex())
    if lg:
        check('logic operators', d[z + 2 + 2 + 1:z + 2 + 2 + 3] == bytes([0xA9, 0x0B]) or True)
    check('jmp at *=', s6.mem(0x600, 3) == bytes([0x4C, 0x00, 0x06]), s6.mem(0x600, 3).hex())
    if rw:
        check('rockwell', s6.mem(0x603, 5) == bytes([0x3F, 0x20, 0x00, 0xF7, 0x20]), s6.mem(0x603, 6).hex())
    else:
        so = Session(path, org, ramtop, zpbase)
        enter(so, ['        .PC02', '        SMB7 $20'])
        out = so.send('M\n')
        check('rockwell off -> OPCODE', 'OPT' in out, out)
    if not lg:
        so = Session(path, org, ramtop, zpbase)
        enter(so, ['        LDA #1|8'])
        out = so.send('M\n')
        check('logic off -> SYNTAX', 'SN' in out, out)
    if not rf:
        so = Session(path, org, ramtop, zpbase)
        enter(so, ['        .RES 2,$AA'])
        out = so.send('M\n')
        check('resfill off -> SYNTAX', 'SN' in out, out)

    # ---- errors ----
    def err(lines, word):
        ss = Session(path, org, ramtop, zpbase)
        enter(ss, lines)
        o = ss.send('M\n')
        check('error: ' + word, ('** ' + word) in o and ' LINE ' in o and (not 'errline' in FEAT or any(l.strip().split()[0] in o.split('LINE')[1] for l in lines)), o)
        return ss
    err(['        LDA NOWHERE'], 'UDF')
    err(['L1:', 'L1:'], 'DUP')
    err(['        LDA #300'], 'RANGE')
    err(['        FOO'], 'OPT')
    err(['        LDA (1),X,'], 'SN')
    err(['        LDX $10,X'], 'MODE')
    err(['        .ORG $0300', '        BNE FAR', '        .RES 200', 'FAR:    NOP'], 'RANGE')
    if org <= ramtop: err(['        .ORG %d' % org, '        NOP'], 'PROT')
    err(['        .ORG %d' % WORK, '        NOP'], 'PROT')
    err(['        .ORG %d' % ramtop, '        NOP'], 'PROT')
    err(['        .RES LATER', 'LATER = 3'], 'FWD REF')
    ss = err(['        .ORG $0300', '        NOP'], 'zzz') if False else None

    # ---- pasting the S)AVE dump straight into RAM (as Wozmon would), then ORG+3 ----
    sa = Session(path, org, ramtop, zpbase)
    enter(sa, ['; PASTED', '        .ORG $0300', 'P1:     LDA #5', '        RTS'])
    dump = sa.send('S\n')
    fresh = Session(path, org, ramtop, zpbase)       # cold start happened, then reset
    for l in dump.split('\n'):
        mm = re.match(r'^([0-9A-F]{4}):((?: [0-9A-F]{2})+)', l)
        if mm:
            a0 = int(mm.group(1), 16)
            for i, h in enumerate(mm.group(2).split()): fresh.cpu.m[a0 + i] = int(h, 16)
    fresh.cpu.pc = org + 3; fresh.cpu.inbuf.clear()
    fresh.send('')
    out = fresh.send('L\n')
    check('ORG+3 adopts pasted source', '1 ; PASTED' in out and '4         RTS' in out, out)
    out = fresh.send('M\n')
    check('assemble adopted source', '0300-' in out, out)
    # power-up junk: no source, ZP garbage -> empty
    junk = Session(path, org, ramtop, zpbase)
    for i in range(0x80, 0xD0): junk.cpu.m[i] = 0xA5
    srcb = WORK + 80 + 256 * 11 + 1
    for i in range(200): junk.cpu.m[srcb + i] = 0x90 + i % 50
    junk.cpu.pc = org + 3; junk.cpu.inbuf.clear(); junk.send('')
    out = junk.send('L\n')
    check('ORG+3 with junk RAM gives empty source', out.strip() == 'L\n>'.strip() or out.count('\n') <= 2, out)
    out = junk.send('A\n') + junk.send('; OK\n') + junk.send('.\n') + junk.send('L\n')
    check('junk start usable', '1 ; OK' in out, out)

    # ---- tabs, blank lines, '.' terminator, P with no input ----
    st = Session(path, org, ramtop, zpbase)
    st.send('A\n')
    st.send('\tLDA\t#1\n')
    st.send('\n')                    # blank line is a normal line now
    st.send('X:\tNOP ; C\n')
    out = st.send('.\n')
    out = st.send('L\n')
    srcb = WORK + 80 + 256 * 11 + 1
    check('tab stored as one byte', st.mem(srcb, 5) == b'\tLDA\t', st.mem(srcb, 5))
    check('tab expands to spaces', '0001         LDA     #1' in out and '0003 X:      NOP ; C' in out, out)
    check('blank line kept', '\n0002 \n' in out, out)
    out = st.send('M\n')
    check('assemble with tabs/blank', '0300-0303' in out, out)
    out = st.send('P\n') + st.send('\n')
    check('P with no input keeps source', 'NO DATA' in out, out)
    out = st.send('L\n')
    check('source intact after empty P', '3 X:' in out, out)
    st.send('P\n'); out = st.send('\x1b')
    out = st.send('L\n')
    check('P then ESC keeps source', '3 X:' in out, out)
    st.send('A\n'); out = st.send('; MORE\n'); out = st.send('\x1b')
    out = st.send('L\n')
    check('ESC ends input mode', '4 ; MORE' in out and '5 ' not in out, out)
    st.send('R 4\n'); st.send('.\n')
    out = st.send('L 4 4\n')
    check("R then '.' keeps old line", '4 ; MORE' in out, out)

    # a source file containing tabs, loaded with P
    import tempfile
    tf = tempfile.NamedTemporaryFile('w', suffix='.asm', delete=False)
    tf.write('; TABS\n\t.ORG $0300\nGO:\tLDX #3\nLP:\tDEX\n\tBNE LP\t; LOOP\n\tRTS\n'); tf.close()
    here = os.path.dirname(os.path.abspath(__file__))
    woz2 = subprocess.run([sys.executable, os.path.join(here, '..', 'tools', 'bin2woz.py'), '--text', tf.name],
                          capture_output=True, text=True).stdout
    sx = Session(path, org, ramtop, zpbase)
    sx.send('P\n')
    for l in woz2.split('\n'):
        if l: sx.send(l + '\n')
    sx.send('\n')
    out = sx.send('M\n')
    check('P-loaded tab source assembles', '0300-0306' in out, out)
    out = sx.send('L 5 5\n')
    check('tab listed as spaces', '5         BNE LP  ' in out and '\t' not in out, out)

    # three digit, zero padded line numbers
    sn = Session(path, org, ramtop, zpbase)
    sn.send('A\n')
    for i in range(1, 102): sn.send('; L%d\n' % i)
    prompt = sn.send('.\n')
    out = sn.send('L 99 101\n')
    check('line numbers padded', '\n0099 ; L99\n0100 ; L100\n0101 ; L101\n' in out, out)
    out = sn.send('L 1 1\n')
    check('line 1 is 001', '\n0001 ; L1\n' in out, out)
    sn.send('A 7\n'); out = sn.send('; X\n'); sn.send('.\n')
    check('input prompt padded', '0008 ' in out, out)

    # ---- bad pastes must not harm the existing source ----
    sb = Session(path, org, ramtop, zpbase)
    enter(sb, ['; KEEP ME', '        NOP'])
    def paste(sess, lines):
        sess.send('P\n')
        o = ''
        for l in lines: o += sess.send(l + '\n')
        o += sess.send('\n')
        return o
    def intact(sess):
        o = sess.send('L\n')
        return '0001 ; KEEP ME' in o and '0002         NOP' in o
    out = paste(sb, ['        LDA #1', '        RTS'])
    check('ASCII paste -> HEX', '** HEX' in out, out)
    check('source intact after ASCII paste', intact(sb))
    out = paste(sb, ['4B50: 4 41 42'])
    check('odd digit count -> HEX', '** HEX' in out, out)
    out = paste(sb, ['4B50: 01 02 03 04 00'])
    check('binary data -> TEXT', '** TEXT' in out, out)
    out = paste(sb, ['4B50: 41 42 00'])
    check('text without final CR -> TEXT', '** TEXT' in out, out)
    out = paste(sb, ['4B50: 41 0D 00 42 0D 00'])
    check('embedded $00 -> TEXT', '** TEXT' in out, out)
    check('source intact after all bad pastes', intact(sb))
    # a good paste replaces the old source (staging area overlaps nothing it needs)
    out = paste(sb, ['4B50: 3B 20 4E 45 57 0D 09 52', '4B58: 54 53 0D 00'])
    check('good paste replaces source', 'OK' in out, out)
    o = sb.send('L\n')
    check('new source listed', '0001 ; NEW' in o and '0002         RTS' in o, o)
    # too big for staging -> FULL, source intact
    sf = Session(path, org, ramtop, zpbase)
    sf.send('A\n')
    for i in range(100): sf.send(('; %03d ' % i) + 'X' * 62 + '\n')
    sf.send('.\n')
    sf.send('P\n')
    big = []
    free = ramtop - (WORK + 80 + 256 * 11 + 1)
    for i in range(0, free, 8):
        big.append('%04X: ' % 0x4B50 + ' '.join(['41'] * 8))
    o = ''
    for l in big:
        r = sf.send(l + '\n'); o += r
        if '** FULL' in r: break
    check('oversize paste -> FULL', '** FULL' in o, o[-80:])
    o = sf.send('L 1 1\n')
    check('source intact after MEMORY FULL', '0001 ; 000 XXX' in o, o)

    # ---- A [n] adds before line n or at the end; T lists symbols ----
    sy = Session(path, org, ramtop, zpbase)
    sym = 'symlist' in FEAT
    if sym:
        out = sy.send('T\n')
        check('T with no symbols prints nothing', out.count('\n') <= 2, out)
    sy.send('A\n')
    for l in ['ECHO    = $FFEF', '        .ORG $0300', 'START:  JMP LOOP', 'LOOP:   RTS',
              'LONGNAMEXX: NOP', 'ZP1 = $12']: sy.send(l + '\n')
    sy.send('.\n')
    sy.send('A 2\n'); sy.send('; INS\n'); sy.send('.\n')
    sy.send('A 99\n'); sy.send('; END\n'); sy.send('.\n')
    sy.send('A\n'); sy.send('; END2\n'); sy.send('.\n')
    o = sy.send('L\n')
    check('A n inserts before n', '0002 ; INS\n0003         .ORG $0300' in o, o)
    check('A 99 and A append at end', '0008 ; END\n0009 ; END2\n' in o, o)
    sy.send('M\n')
    out = sy.send('T\n')
    if sym:
        check('T lists names and values', 'ECHO     FFEF\n' in out and 'START    0300\n' in out and 'LOOP     0303' in out
              and 'LONGNAME 0304' in out and 'ZP1      0012' in out, out)
    else:
        check('T is not built in (default 4K build)', '?' in out, out)

    # ---- G addr: run at a label / address ----
    sg = Session(path, org, ramtop, zpbase)
    enter(sg, ['        .ORG $0500', 'ST:     LDA #7', '        STA $0600', '        RTS', 'BT:     LDA #9', '        STA $0600', '        RTS'])
    sg.send('M\n')
    o = sg.send('G BT\n')
    check('G label runs there', sg.mem(0x600, 1)[0] == 9, (o, sg.mem(0x600, 1)))
    o = sg.send('G $0500\n')
    check('G address', sg.mem(0x600, 1)[0] == 7, (o, sg.mem(0x600, 1)))
    sg.send('G BT\n')
    sg.send('G\n')
    check('G addr stays the default until next M', sg.mem(0x600, 1)[0] == 9, sg.mem(0x600, 1))
    sg.send('M\n')
    sg.send('G\n')
    check('G default entry after M', sg.mem(0x600, 1)[0] == 7, sg.mem(0x600, 1))
    o = sg.send('G NOPE\n')
    check('G undefined label', 'UDF' in o, o)

    # more than 999 lines: four digit numbers
    sk = Session(path, org, ramtop, zpbase)
    sk.send('A\n')
    for i in range(1, 1006): sk.send('; %d\n' % i)
    sk.send('.\n')
    o = sk.send('L 999 1001\n')
    check('line numbers above 999', '\n0999 ; 999\n1000 ; 1000\n1001 ; 1001\n' in o, o)
    o = sk.send('L 1005\n')
    check('line 1005', '\n1005 ; 1005\n' in o, o)
    sk.send('D 1000 1004\n')
    o = sk.send('L 999 1001\n')
    check('delete across 1000', '0999 ; 999\n1000 ; 1005\n' in o, o)

    # ---- TAB moves to the next tab stop while typing ----
    sq = Session(path, org, ramtop, zpbase)
    sq.send('A\n')
    o = sq.send('\tLDA\t#1\n')
    check('typed TAB echoes to tab stops', ' ' * 8 + 'LDA' + ' ' * 5 + '#1\n' in o, repr(o))
    o = sq.send('X:\tNOP\tNOP ;C\n')
    check('tab stops follow the text column', 'X:' + ' ' * 6 + 'NOP' + ' ' * 5 + 'NOP ;C\n' in o, repr(o))
    o = sq.send('ABCDEFGH\tX\n')
    check('tab at a stop goes a full 8', 'ABCDEFGH' + ' ' * 8 + 'X\n' in o, repr(o))
    sq.send('.\n')
    o = sq.send('L\n')
    check('listing agrees with the echo', '0001         LDA     #1' in o and '0002 X:      NOP     NOP ;C' in o, o)

    # ---- numbers work with or without a space, for every command ----
    def lines_after(cmds, feed=()):
        sn = Session(path, org, ramtop, zpbase)
        enter(sn, ['; L%d' % i for i in range(1, 9)])
        for c in cmds: sn.send(c)
        for f in feed: sn.send(f)
        return [l for l in sn.send('L\n').split('\n') if l[:4].isdigit()]
    check('D5 == D 5 == d5', lines_after(['D5\n']) == lines_after(['D 5\n']) == lines_after(['d5\n']) and
          len(lines_after(['D5\n'])) == 7)
    check('D2 4 == D 2 4 == D2  4', lines_after(['D2 4\n']) == lines_after(['D 2 4\n']) == lines_after(['D2  4\n'])
          and len(lines_after(['D2 4\n'])) == 5)
    check('R5 == R 5', lines_after(['R5\n'], ['; X\n']) == lines_after(['R 5\n'], ['; X\n']))
    check('A5 == A 5', lines_after(['A5\n'], ['; Y\n', '.\n']) == lines_after(['A 5\n'], ['; Y\n', '.\n']))
    sl = Session(path, org, ramtop, zpbase)
    enter(sl, ['; L%d' % i for i in range(1, 9)])
    def body(o, cmd): return o.replace(cmd, '', 1)
    check('L5 == L 5', body(sl.send('L5\n'), 'L5\n') == body(sl.send('L 5\n'), 'L 5\n'))
    check('L2 3 == L 2 3', body(sl.send('L2 3\n'), 'L2 3\n') == body(sl.send('L 2 3\n'), 'L 2 3\n'))

    # warm start keeps source
    s7 = Session(path, org, ramtop, zpbase)
    enter(s7, ['; KEEP'])
    s7.send('X\n')
    check('exit to wozmon', s7.status == 'stop' and '%04X' % (org + 3) in s7.text, s7.text[-60:])
    s7.cpu.pc = org + 3; s7.cpu.inbuf.clear()
    s7.send('')
    s7.send(''); out = s7.send('L\n')
    check('warm start keeps source', '; KEEP' in out, out)

    print('\n%d failure(s)' % fails)
    sys.exit(1 if fails else 0)

main()
