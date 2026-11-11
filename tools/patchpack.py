"""List or extract Bionic Commando Rearmed title update packs (bundles/patch.bundle.pack in Title Update #1).

Layout (little-endian): u32 entry count, then per entry: name\\0, u32 offset, u32 0, u32 packed size, u32 size.
Packed size 0 means stored as is. Otherwise the data is XMemCompress LZX (window 128 KB) in chunks:
  2 bytes big-endian compressed size, output 32768 bytes; or FF, 2 bytes output size, 2 bytes compressed size.
The chunks of one entry share one LZX stream state; the bit reader restarts at each chunk.

usage: python patchpack.py <patch.bundle.pack> list
       python patchpack.py <patch.bundle.pack> extract <outdir>
"""
import os, struct, sys

WINDOW_BITS = 17
NUM_CHARS = 256
PRETREE = 20
LENTREE = 249
ALIGNTREE = 8

EXTRA = []
j = 0
for i in range(0, 52, 2):
    EXTRA += [j, j]
    if i != 0 and j < 17:
        j += 1
BASE = [0]
for i in range(51):
    BASE.append(BASE[-1] + (1 << EXTRA[i]))
POSITION_SLOTS = {15: 30, 16: 32, 17: 34, 18: 36, 19: 38, 20: 42, 21: 50}[WINDOW_BITS]
MAINTREE = NUM_CHARS + POSITION_SLOTS * 8


class Bits:
    def __init__(self, data):
        self.d = data
        self.p = 0
        self.buf = 0
        self.n = 0

    def _fill(self, need):
        while self.n < need:
            if self.p + 1 < len(self.d):
                w = self.d[self.p] | (self.d[self.p + 1] << 8)
            elif self.p < len(self.d):
                w = self.d[self.p]
            else:
                w = 0
            self.p += 2
            self.buf = (self.buf << 16) | w
            self.n += 16

    def peek(self, k):
        self._fill(k)
        return (self.buf >> (self.n - k)) & ((1 << k) - 1)

    def drop(self, k):
        self.n -= k
        self.buf &= (1 << self.n) - 1

    def read(self, k):
        if k == 0:
            return 0
        v = self.peek(k)
        self.drop(k)
        return v

    def align16(self):
        # Drop to the next 16-bit boundary; buffered whole words are given back to the byte stream.
        self.p -= 2 * (self.n // 16)
        self.n = 0
        self.buf = 0


class Huff:
    def __init__(self, lengths):
        self.max = max(lengths) if lengths and max(lengths) else 0
        self.table = {}
        code = 0
        for ln in range(1, self.max + 1):
            for sym, l in enumerate(lengths):
                if l == ln:
                    self.table[(ln, code)] = sym
                    code += 1
            code <<= 1

    def decode(self, b):
        if self.max == 0:
            raise ValueError("empty tree")
        v = b.peek(self.max)
        for ln in range(1, self.max + 1):
            sym = self.table.get((ln, v >> (self.max - ln)))
            if sym is not None:
                b.drop(ln)
                return sym
        raise ValueError("bad huffman code")


class Lzx:
    def __init__(self):
        self.win = bytearray()
        self.R = [1, 1, 1]
        self.main_len = [0] * MAINTREE
        self.len_len = [0] * LENTREE
        self.block_type = 0
        self.remaining = 0
        self.header = False

    def read_lengths(self, b, lens, first, last):
        pre = Huff([b.read(4) for _ in range(PRETREE)])
        x = first
        while x < last:
            z = pre.decode(b)
            if z == 17:
                for _ in range(b.read(4) + 4):
                    lens[x] = 0; x += 1
            elif z == 18:
                for _ in range(b.read(5) + 20):
                    lens[x] = 0; x += 1
            elif z == 19:
                n = b.read(1) + 4
                z = pre.decode(b)
                v = (lens[x] - z + 17) % 17
                for _ in range(n):
                    lens[x] = v; x += 1
            else:
                lens[x] = (lens[x] - z + 17) % 17
                x += 1

    def start_block(self, b):
        self.block_type = b.read(3)
        hi = b.read(16)
        lo = b.read(8)
        self.remaining = (hi << 8) | lo
        if self.block_type == 2:
            self.align = Huff([b.read(3) for _ in range(ALIGNTREE)])
        if self.block_type in (1, 2):
            self.read_lengths(b, self.main_len, 0, NUM_CHARS)
            self.read_lengths(b, self.main_len, NUM_CHARS, MAINTREE)
            self.main = Huff(self.main_len)
            self.read_lengths(b, self.len_len, 0, LENTREE)
            self.lent = Huff(self.len_len) if any(self.len_len) else None
        elif self.block_type == 3:
            b.align16()
            d = b.d
            self.R = list(struct.unpack_from('<III', d, b.p))
            b.p += 12
        else:
            raise ValueError(f"bad block type {self.block_type}")

    def frame(self, chunk, out_size):
        b = Bits(chunk)
        if not self.header:
            if b.read(1):
                b.read(32)  # E8 translation file size; not used by these files
            self.header = True
        target = len(self.win) + out_size
        while len(self.win) < target:
            if self.remaining == 0:
                if self.block_type == 3 and (self.block_len_odd):
                    b.p += 1
                self.start_block(b)
                self.block_len_odd = self.remaining & 1
            run = min(self.remaining, target - len(self.win))
            start = len(self.win)
            if self.block_type == 3:
                self.win += b.d[b.p:b.p + run]
                b.p += run
            else:
                while len(self.win) - start < run:
                    self.symbol(b)
            self.remaining -= len(self.win) - start
        return bytes(self.win[target - out_size:target])

    def symbol(self, b):
        m = self.main.decode(b)
        if m < NUM_CHARS:
            self.win.append(m)
            return
        m -= NUM_CHARS
        length = m & 7
        if length == 7:
            length += self.lent.decode(b)
        length += 2
        slot = m >> 3
        R = self.R
        if slot == 0:
            off = R[0]
        elif slot == 1:
            off = R[1]; R[1] = R[0]; R[0] = off
        elif slot == 2:
            off = R[2]; R[2] = R[0]; R[0] = off
        else:
            extra = EXTRA[slot]
            off = BASE[slot] - 2
            if self.block_type == 2 and extra >= 3:
                off += (b.read(extra - 3) << 3) + self.align.decode(b)
            else:
                off += b.read(extra)
            R[2] = R[1]; R[1] = R[0]; R[0] = off
        w = self.win
        src = len(w) - off
        if src < 0:
            raise ValueError("match before window start")
        for k in range(length):
            w.append(w[src + k])


def unpack(raw, size):
    lz = Lzx()
    lz.block_len_odd = 0
    out = bytearray()
    q = 0
    while len(out) < size:
        if raw[q] == 0xFF:
            fs = (raw[q + 1] << 8) | raw[q + 2]
            bs = (raw[q + 3] << 8) | raw[q + 4]
            q += 5
        else:
            fs = 0x8000
            bs = (raw[q] << 8) | raw[q + 1]
            q += 2
        out += lz.frame(raw[q:q + bs], fs)
        q += bs
    return bytes(out)


def entries(path):
    d = open(path, 'rb').read()
    n = struct.unpack_from('<I', d, 0)[0]
    p = 4
    for _ in range(n):
        e = d.index(b'\0', p)
        name = d[p:e].decode('latin-1')
        p = e + 1
        off, _z, cs, us = struct.unpack_from('<IIII', d, p)
        p += 16
        yield name, off, cs, us, d


def main():
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(2)
    for name, off, cs, us, d in entries(sys.argv[1]):
        if sys.argv[2] == 'list':
            print(f'{off:8X} {cs:8d} {us:8d} {name}')
            continue
        data = d[off:off + us] if cs == 0 else unpack(d[off:off + cs], us)
        fp = os.path.join(sys.argv[3], *name.split(chr(92)))
        os.makedirs(os.path.dirname(fp), exist_ok=True)
        open(fp, 'wb').write(data)
        print(f'{len(data):8d} {name}')


if __name__ == '__main__':
    main()
