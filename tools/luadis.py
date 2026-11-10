"""List compiled Lua 5.1 chunks (.luac from quick.bundle): functions, constants and instructions with line numbers.

Bionic Commando Rearmed's chunks are big-endian, with 4-byte int/size_t/instruction and 4-byte float numbers.
usage: python luadis.py <file.luac> [function name filter]
"""
import struct, sys

OPS = ["MOVE", "LOADK", "LOADBOOL", "LOADNIL", "GETUPVAL", "GETGLOBAL", "GETTABLE", "SETGLOBAL", "SETUPVAL", "SETTABLE", "NEWTABLE", "SELF",
       "ADD", "SUB", "MUL", "DIV", "MOD", "POW", "UNM", "NOT", "LEN", "CONCAT", "JMP", "EQ", "LT", "LE", "TEST", "TESTSET", "CALL", "TAILCALL",
       "RETURN", "FORLOOP", "FORPREP", "TFORLOOP", "SETLIST", "CLOSE", "CLOSURE", "VARARG"]


class R:
    def __init__(s, d):
        s.d, s.p = d, 0
        assert d[:4] == b"\x1bLua", d[:4]
        ver, fmt, endian, si, ss, sins, snum, integral = d[4:12]
        s.big = endian == 0
        s.e = ">" if s.big else "<"
        s.numfmt = {4: "f", 8: "d"}[snum] if not integral else {4: "i", 8: "q"}[snum]
        s.numsize = snum
        s.p = 12

    def u8(s): v = s.d[s.p]; s.p += 1; return v
    def i32(s): v = struct.unpack_from(s.e + "i", s.d, s.p)[0]; s.p += 4; return v
    def num(s): v = struct.unpack_from(s.e + s.numfmt, s.d, s.p)[0]; s.p += s.numsize; return v
    def str(s):
        n = s.i32()
        if n == 0: return None
        v = s.d[s.p:s.p + n - 1].decode("latin-1"); s.p += n; return v

    def func(s, parent_src=None):
        f = {}
        f["src"] = s.str() or parent_src
        f["line"] = s.i32(); f["last"] = s.i32()
        f["nups"], f["nparams"], f["vararg"], f["maxstack"] = s.u8(), s.u8(), s.u8(), s.u8()
        n = s.i32(); f["code"] = list(struct.unpack_from(s.e + "%dI" % n, s.d, s.p)); s.p += 4 * n
        n = s.i32(); f["k"] = []
        for _ in range(n):
            t = s.u8()
            if t == 0: f["k"].append(None)
            elif t == 1: f["k"].append(bool(s.u8()))
            elif t == 3: f["k"].append(s.num())
            elif t == 4: f["k"].append(s.str())
            else: raise ValueError("constant type %d" % t)
        n = s.i32(); f["p"] = [s.func(f["src"]) for _ in range(n)]
        n = s.i32(); f["lines"] = list(struct.unpack_from(s.e + "%di" % n, s.d, s.p)); s.p += 4 * n
        n = s.i32(); f["locals"] = []
        for _ in range(n): nm = s.str(); a = s.i32(); b = s.i32(); f["locals"].append((nm, a, b))
        n = s.i32(); f["upvals"] = [s.str() for _ in range(n)]
        return f


def kstr(f, i):
    v = f["k"][i]
    return repr(v) if isinstance(v, str) else str(v)


def rk(f, x):
    return "K(%s)" % kstr(f, x - 256) if x >= 256 else "R%d" % x


def dis(f, name, out, flt):
    show = not flt or flt in name
    if show:
        out.append("function %s  (line %d-%d, %d params, %d upvalues)" % (name, f["line"], f["last"], f["nparams"], f["nups"]))
        for pc, ins in enumerate(f["code"]):
            op = ins & 0x3F; a = (ins >> 6) & 0xFF; c = (ins >> 14) & 0x1FF; b = (ins >> 23) & 0x1FF; bx = ins >> 14; sbx = bx - 131071
            o = OPS[op] if op < len(OPS) else "OP%d" % op
            line = f["lines"][pc] if pc < len(f["lines"]) else 0
            if o in ("LOADK", "GETGLOBAL", "SETGLOBAL"): arg = "R%d %s" % (a, kstr(f, bx))
            elif o in ("GETTABLE", "SELF"): arg = "R%d R%d %s" % (a, b, rk(f, c))
            elif o == "SETTABLE": arg = "R%d %s %s" % (a, rk(f, b), rk(f, c))
            elif o in ("ADD", "SUB", "MUL", "DIV", "MOD", "POW", "EQ", "LT", "LE"): arg = "%d %s %s" % (a, rk(f, b), rk(f, c))
            elif o in ("JMP", "FORLOOP", "FORPREP"): arg = "R%d -> %d" % (a, pc + 1 + sbx)
            elif o == "CLOSURE": arg = "R%d proto %d" % (a, bx)
            elif o == "GETUPVAL": arg = "R%d %s" % (a, f["upvals"][b] if b < len(f["upvals"]) else "U%d" % b)
            else: arg = "%d %d %d" % (a, b, c)
            out.append("  %4d [%4d] %-9s %s" % (pc, line, o, arg))
    # name nested functions after the key they are stored under, where the code makes that plain
    for i, p in enumerate(f["p"]):
        nm = "%s/%d" % (name, i)
        for pc, ins in enumerate(f["code"]):
            if (ins & 0x3F) == 36 and (ins >> 14) == i:
                a = (ins >> 6) & 0xFF
                for nxt in f["code"][pc + 1:pc + 4]:
                    op = nxt & 0x3F
                    if op == 9 and ((nxt >> 23) & 0x1FF) >= 256 and ((nxt >> 14) & 0x1FF) == a:
                        nm = "%s.%s" % (name, f["k"][((nxt >> 23) & 0x1FF) - 256]); break
                    if op == 7 and ((nxt >> 6) & 0xFF) == a:
                        nm = str(f["k"][nxt >> 14]); break
        dis(p, nm, out, flt)


def main():
    d = open(sys.argv[1], "rb").read()
    r = R(d)
    f = r.func()
    out = []
    dis(f, "main", out, sys.argv[2] if len(sys.argv) > 2 else None)
    print("\n".join(out))


if __name__ == "__main__":
    main()
