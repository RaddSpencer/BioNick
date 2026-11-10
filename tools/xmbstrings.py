"""Dump Diesel binary XML string sets (local/<language>/strings/*.xmb from quick.bundle) as plain text.

Format ("XML\x01"): u32 string count, that many NUL-terminated strings, then u32 words, one node tree from the root:
{unknown word (1), name, attribute count, (name, value) x count, child count, children}. Names and values index the string table.
usage: python xmbstrings.py <out.txt> <file.xmb> [...]
"""
import os, struct, sys

def parse(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'XML\x01', path
    n = struct.unpack_from('<I', d, 4)[0]
    strs, p = [], 8
    for _ in range(n):
        e = d.index(b'\0', p); strs.append(d[p:e]); p = e + 1
    words = struct.unpack_from('<%dI' % ((len(d) - p) // 4), d, p)
    pos = [0]
    def w():
        v = words[pos[0]]; pos[0] += 1; return v
    def node():
        w(); name = w(); attrs = {}          # first word is always 1 here (meaning unknown)
        for _ in range(w()):
            k = w(); v = w(); attrs[strs[k]] = strs[v]
        kids = [node() for _ in range(w())]
        return strs[name], attrs, kids
    return [node()]

def text(b):
    try: return b.decode('utf-8')
    except UnicodeDecodeError: return b.decode('cp1252')

def main():
    out = open(sys.argv[1], 'w', encoding='utf-8')
    for path in sys.argv[2:]:
        out.write(f'==== {os.path.splitext(os.path.basename(path))[0]} ====\n\n')
        for root in parse(path):
            for tag, attrs, _ in root[2]:
                if b'id' in attrs:
                    v = text(attrs.get(b'value', b'')).replace('\r\n', '\n').replace('\n', '\n    ')
                    out.write(f'{text(attrs[b"id"])}\n    {v}\n')
        out.write('\n')

if __name__ == '__main__':
    main()
