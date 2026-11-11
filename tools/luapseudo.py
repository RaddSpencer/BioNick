"""Make tools/luadis.py output easier to read: each test instruction and the JMP after it become one
"if <condition> goto <n>" line, and constants are shown inline. Lua 5.1 semantics:
  EQ/LT/LE A B C  -> the next JMP runs when (B op C) == A
  TEST A C        -> the next JMP runs when bool(R[A]) == C
  TESTSET A B C   -> the next JMP runs (after R[A] = R[B]) when bool(R[B]) == C
usage: python luapseudo.py <file.luac> [function name] [occurrence]
"""
import os, re, subprocess, sys

OPS = {'EQ': '==', 'LT': '<', 'LE': '<='}
NEG = {'==': '~=', '<': '>=', '<=': '>'}


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = subprocess.run([sys.executable, '-I', os.path.join(here, 'luadis.py'), sys.argv[1]],
                         capture_output=True, text=True).stdout.splitlines()
    want = sys.argv[2] if len(sys.argv) > 2 else None
    occ = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    seen, keep = 0, want is None
    rows = []
    for l in out:
        if l.startswith('function '):
            if want is not None:
                name = l.split()[1]
                if name == want:
                    seen += 1
                keep = name == want and seen == occ
            if keep:
                rows.append(('F', l))
            continue
        if not keep:
            continue
        m = re.match(r'\s*(\d+) \[\s*\d+\]\s+(\w+)\s*(.*)$', l)
        if m:
            rows.append(('I', int(m.group(1)), m.group(2), m.group(3).strip()))
    i = 0
    while i < len(rows):
        r = rows[i]
        if r[0] == 'F':
            print(r[1]); i += 1; continue
        _, pc, op, args = r
        nxt = rows[i + 1] if i + 1 < len(rows) and rows[i + 1][0] == 'I' else None
        tgt = None
        if nxt and nxt[2] == 'JMP':
            mm = re.search(r'-> (\d+)', nxt[3])
            tgt = mm.group(1) if mm else None
        if op in OPS and tgt:
            a, b, c = args.split(None, 2)
            o = OPS[op] if a == '1' else NEG[OPS[op]]
            print(f'{pc:5d}  if {b} {o} {c} goto {tgt}')
            i += 2; continue
        if op == 'TEST' and tgt:
            a, _, c = args.split()
            print(f'{pc:5d}  if {"" if c == "1" else "not "}R{a} goto {tgt}')
            i += 2; continue
        if op == 'TESTSET' and tgt:
            a, b, c = args.split()
            print(f'{pc:5d}  R{a} = R{b}; if {"" if c == "1" else "not "}R{b} goto {tgt}   (else R{a} unchanged)')
            i += 2; continue
        if op == 'JMP':
            mm = re.search(r'-> (\d+)', args)
            print(f'{pc:5d}  goto {mm.group(1) if mm else args}')
        else:
            print(f'{pc:5d}  {op:9s} {args}')
        i += 1


if __name__ == '__main__':
    main()
