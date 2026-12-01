"""Minimal NMOS 6502 emulator with an Apple-1 style keyboard/display."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import gen_optab

NAMES, MN, MD = gen_optab.build()
MODES = gen_optab.MODES

class NeedInput(Exception): pass
class Halt(Exception): pass

class CPU:
    def __init__(self):
        self.m = bytearray(65536)
        self.a = self.x = self.y = 0
        self.sp = 0xFF
        self.pc = 0
        self.n = self.v = self.z = self.c = self.i = self.d = 0
        self.inbuf = []
        self.out = []
        self.steps = 0
        # Wozmon-style ECHO at $FFEF
        self.m[0xFFEF:0xFFEF + 9] = bytes([0x2C,0x12,0xD0,0x30,0xFB,0x8D,0x12,0xD0,0x60])
        self.stop_at = {0xFF00}

    def rd(self, a):
        if a == 0xD011:
            if self.inbuf: return 0x80
            raise NeedInput()
        if a == 0xD010:
            return self.inbuf.pop(0) | 0x80
        if a == 0xD012: return 0
        return self.m[a]

    def wr(self, a, v):
        if a == 0xD012: self.out.append(v & 0x7F); return
        if 0xD000 <= a < 0xE000: return
        self.m[a] = v

    def push(self, v): self.m[0x100 + self.sp] = v & 255; self.sp = (self.sp - 1) & 255
    def pull(self): self.sp = (self.sp + 1) & 255; return self.m[0x100 + self.sp]
    def flags(self):
        return (self.n<<7)|(self.v<<6)|0x20|(self.d<<3)|(self.i<<2)|(self.z<<1)|self.c
    def setflags(self, p):
        self.n=(p>>7)&1; self.v=(p>>6)&1; self.d=(p>>3)&1; self.i=(p>>2)&1; self.z=(p>>1)&1; self.c=p&1
    def nz(self, v):
        v &= 255; self.n = v >> 7; self.z = int(v == 0); return v

    def step(self):
        m = self.m
        op = m[self.pc]
        if MN[op] == 0xFF or (MD[op] & 0x80):
            raise Halt("illegal opcode %02X at %04X" % (op, self.pc))
        name = NAMES[MN[op]]; mode = MODES[MD[op] & 0x7F]
        pc = self.pc
        b1 = m[(pc+1) & 0xFFFF]; w = b1 | (m[(pc+2) & 0xFFFF] << 8)
        ea = None
        if mode == 'imm': ea = ('i', b1)
        elif mode == 'zp': ea = b1
        elif mode == 'zpx': ea = (b1 + self.x) & 255
        elif mode == 'zpy': ea = (b1 + self.y) & 255
        elif mode == 'abs': ea = w
        elif mode == 'abx': ea = (w + self.x) & 0xFFFF
        elif mode == 'aby': ea = (w + self.y) & 0xFFFF
        elif mode == 'inx':
            z = (b1 + self.x) & 255; ea = m[z] | (m[(z+1) & 255] << 8)
        elif mode == 'iny':
            ea = ((m[b1] | (m[(b1+1) & 255] << 8)) + self.y) & 0xFFFF
        elif mode == 'ind':
            ea = m[w] | (m[(w & 0xFF00) | ((w+1) & 0xFF)] << 8)
        length = {'imp':1,'acc':1,'imm':2,'zp':2,'zpx':2,'zpy':2,'abs':3,'abx':3,'aby':3,
                  'ind':3,'inx':2,'iny':2,'rel':2}[mode]
        self.pc = (pc + length) & 0xFFFF
        def val():
            return ea[1] if isinstance(ea, tuple) else self.rd(ea)
        n = name
        if n == 'LDA': self.a = self.nz(val())
        elif n == 'LDX': self.x = self.nz(val())
        elif n == 'LDY': self.y = self.nz(val())
        elif n == 'STA': self.wr(ea, self.a)
        elif n == 'STX': self.wr(ea, self.x)
        elif n == 'STY': self.wr(ea, self.y)
        elif n == 'AND': self.a = self.nz(self.a & val())
        elif n == 'ORA': self.a = self.nz(self.a | val())
        elif n == 'EOR': self.a = self.nz(self.a ^ val())
        elif n in ('ADC', 'SBC'):
            v = val()
            if n == 'SBC': v ^= 0xFF
            r = self.a + v + self.c
            self.v = int(((self.a ^ r) & (v ^ r) & 0x80) != 0)
            self.c = int(r > 255); self.a = self.nz(r)
        elif n in ('CMP', 'CPX', 'CPY'):
            r = {'CMP': self.a, 'CPX': self.x, 'CPY': self.y}[n]
            t = r - val(); self.c = int(t >= 0); self.nz(t)
        elif n == 'BIT':
            v = val(); self.z = int((self.a & v) == 0); self.n = v >> 7; self.v = (v >> 6) & 1
        elif n in ('ASL', 'LSR', 'ROL', 'ROR'):
            v = self.a if mode == 'acc' else self.rd(ea)
            if n == 'ASL': c = v >> 7; v = (v << 1) & 255
            elif n == 'LSR': c = v & 1; v >>= 1
            elif n == 'ROL': c = v >> 7; v = ((v << 1) | self.c) & 255
            else: c = v & 1; v = (v >> 1) | (self.c << 7)
            self.c = c; v = self.nz(v)
            if mode == 'acc': self.a = v
            else: self.wr(ea, v)
        elif n in ('INC', 'DEC'):
            v = self.nz(self.rd(ea) + (1 if n == 'INC' else -1)); self.wr(ea, v)
        elif n == 'INX': self.x = self.nz(self.x + 1)
        elif n == 'INY': self.y = self.nz(self.y + 1)
        elif n == 'DEX': self.x = self.nz(self.x - 1)
        elif n == 'DEY': self.y = self.nz(self.y - 1)
        elif n == 'TAX': self.x = self.nz(self.a)
        elif n == 'TAY': self.y = self.nz(self.a)
        elif n == 'TXA': self.a = self.nz(self.x)
        elif n == 'TYA': self.a = self.nz(self.y)
        elif n == 'TSX': self.x = self.nz(self.sp)
        elif n == 'TXS': self.sp = self.x
        elif n == 'PHA': self.push(self.a)
        elif n == 'PHP': self.push(self.flags() | 0x10)
        elif n == 'PLA': self.a = self.nz(self.pull())
        elif n == 'PLP': self.setflags(self.pull())
        elif n == 'CLC': self.c = 0
        elif n == 'SEC': self.c = 1
        elif n == 'CLD': self.d = 0
        elif n == 'SED': self.d = 1
        elif n == 'CLI': self.i = 0
        elif n == 'SEI': self.i = 1
        elif n == 'CLV': self.v = 0
        elif n == 'NOP': pass
        elif n == 'JMP': self.pc = ea
        elif n == 'JSR':
            r = (self.pc - 1) & 0xFFFF; self.push(r >> 8); self.push(r & 255); self.pc = ea
        elif n == 'RTS':
            lo = self.pull(); hi = self.pull(); self.pc = ((hi << 8 | lo) + 1) & 0xFFFF
        elif n == 'RTI':
            self.setflags(self.pull()); lo = self.pull(); hi = self.pull(); self.pc = hi << 8 | lo
        elif n == 'BRK': raise Halt("BRK at %04X" % pc)
        elif mode == 'rel':
            cond = {'BCC': not self.c, 'BCS': self.c, 'BEQ': self.z, 'BNE': not self.z,
                    'BMI': self.n, 'BPL': not self.n, 'BVC': not self.v, 'BVS': self.v}[n]
            if cond:
                off = b1 - 256 if b1 > 127 else b1
                self.pc = (self.pc + off) & 0xFFFF
        else: raise Halt("unimplemented " + n)
        self.steps += 1

    def run(self, limit=50_000_000):
        """Run until input is needed or a stop address is reached."""
        try:
            while self.steps < limit:
                if self.pc in self.stop_at: return 'stop'
                self.step()
        except NeedInput:
            return 'input'
        raise Halt("step limit")
