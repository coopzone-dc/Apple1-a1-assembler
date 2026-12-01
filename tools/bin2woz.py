#!/usr/bin/env python3
"""Convert a file to Wozmon-style hex, ready to paste into an Apple-1.

Binary image (default):
    bin2woz.py --org 0x2000 --run -o a1asm.woz build/a1asm.bin
  -> lines like  2000: 4C 12 20 ...   and, with --run, a final  2000R

Source text for the L)OAD command of a1asm:
    bin2woz.py --text -o hello.src.woz examples/hello.asm
  -> the text (upper-cased, CR line ends, $00 terminator) as hex lines.
     Paste them after choosing L)OAD, then press RETURN on an empty line.
"""
import argparse
import sys

def num(s):
    return int(s, 0)

def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("-o", "--output", help="output file (default: stdout)")
    ap.add_argument("--org", type=num, default=0x2000,
                    help="address of the first byte (default 0x2000)")
    ap.add_argument("--run", action="store_true",
                    help="append an 'ADDRR' line that starts the program")
    ap.add_argument("--text", action="store_true",
                    help="treat input as assembler source text for L)OAD")
    ap.add_argument("--per-line", type=int, default=8, help="bytes per line (default 8)")
    ap.add_argument("--eol", choices=("lf", "cr", "crlf"), default="lf",
                    help="line ending of the output (default lf)")
    a = ap.parse_args()

    data = open(a.input, "rb").read()
    if a.text:
        txt = data.decode("ascii", "replace").upper()
        lines = [l.rstrip() for l in txt.replace("\r\n", "\n").replace("\r", "\n").split("\n")]
        while lines and not lines[-1]:
            lines.pop()
        for l in lines:
            if len(l) > 78:
                sys.exit("line too long (max 78): " + l)
        data = ("".join(l + "\r" for l in lines)).encode("ascii") + b"\x00"
    if a.org + len(data) > 0x10000:
        sys.exit("data does not fit in 64K at that address")

    eol = {"lf": "\n", "cr": "\r", "crlf": "\r\n"}[a.eol]
    out = []
    for i in range(0, len(data), a.per_line):
        chunk = data[i:i + a.per_line]
        out.append("%04X: %s" % (a.org + i, " ".join("%02X" % b for b in chunk)))
    if a.run and not a.text:
        out.append("%04XR" % a.org)
    text = eol.join(out) + eol
    if a.output:
        open(a.output, "w", newline="").write(text)
    else:
        sys.stdout.write(text)

if __name__ == "__main__":
    main()
