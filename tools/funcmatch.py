"""Match functions between two recompiled Diesel games by their code, ignoring what moves between builds
(branch displacements and global addresses built with lis + low half).

usage: python funcmatch.py <imageA.bin> <ppcA dir> <imageB.bin> <ppcB dir> [hexaddrA ...]
Without addresses: prints match statistics. With addresses: prints the B function(s) for each A function.
Images are flat memory images based at 0x82000000.
"""
import re, struct, sys, collections, hashlib

BASE = 0x82000000


def load(img_path, ppc_dir):
    img = open(img_path, "rb").read()
    starts = sorted(int(m, 16) for m in re.findall(r"\{\s*0x([0-9A-Fa-f]+),\s*sub_", open(ppc_dir + r"\ppc_func_mapping.cpp").read()))
    return img, starts


def norm_words(img, a, b):
    out, hi = [], {}
    for p in range(a, b, 4):
        w = struct.unpack_from(">I", img, p - BASE)[0]
        op = w >> 26
        rD, rA = (w >> 21) & 31, (w >> 16) & 31
        if op == 18:                       # b / bl
            w &= 0xFC000003
        elif op == 16:                     # bc
            w &= 0xFFFF0003
        elif op == 15 and rA == 0:         # lis
            hi[rD] = 6; w &= 0xFFFF0000
        elif op in (14, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 24, 58, 62) and hi.get(rA):
            w &= 0xFFFF0000                # addi / loads / stores / ori off a lis-built base
        for r in list(hi):
            hi[r] -= 1
            if hi[r] <= 0: del hi[r]
        out.append(w)
    return out


def table(img, starts):
    t = {}
    for i, a in enumerate(starts):
        b = starts[i + 1] if i + 1 < len(starts) else a + 4
        if b - a > 0x20000: b = a + 0x20000
        w = norm_words(img, a, b)
        h = hashlib.md5(struct.pack(">%dI" % len(w), *w)).hexdigest()
        t[a] = (h, b - a)
    return t


def main():
    imgA, sA = load(sys.argv[1], sys.argv[2])
    imgB, sB = load(sys.argv[3], sys.argv[4])
    tA, tB = table(imgA, sA), table(imgB, sB)
    byB = collections.defaultdict(list)
    for a, (h, n) in tB.items(): byB[h].append(a)
    if len(sys.argv) > 5:
        for x in sys.argv[5:]:
            a = int(x, 16)
            h, n = tA.get(a, (None, 0))
            hits = byB.get(h, [])
            print(f"{a:08X} size {n:#x} -> " + (" ".join(f"{b:08X}" for b in hits) if hits else "no match"))
        return
    uniq = sum(1 for a, (h, n) in tA.items() if len(byB.get(h, [])) == 1 and n >= 0x40)
    big = sum(1 for a, (h, n) in tA.items() if n >= 0x40)
    print(f"A functions {len(tA)}, B functions {len(tB)}; of A's {big} functions >= 64 bytes, {uniq} have exactly one match in B")


if __name__ == "__main__":
    main()
