"""Convert Diesel binary XML (.xmb, "XML\\x01") from Bionic Commando Rearmed to readable XML.

Format: "XML\\x01", u32 string count, NUL-terminated strings, then u32 words describing one node tree from the root:
{unknown word (1), name, attribute count, (name, value) x count, child count, children}. Names and values index the string table.
usage: python xmb2xml.py <file.xmb> [<out.xml>]
"""
import struct, sys
from xml.sax.saxutils import quoteattr


def parse(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'XML\x01', path
    n = struct.unpack_from('<I', d, 4)[0]
    strs, p = [], 8
    for _ in range(n):
        e = d.index(b'\0', p); strs.append(d[p:e].decode('utf-8', 'replace')); p = e + 1
    words = struct.unpack_from('<%dI' % ((len(d) - p) // 4), d, p)
    pos = [0]

    def w():
        v = words[pos[0]]; pos[0] += 1; return v

    def node():
        w(); name = strs[w()]
        attrs = [(strs[w()], strs[w()]) for _ in range(w())]
        kids = [node() for _ in range(w())]
        return name, attrs, kids
    return node()


def emit(node, out, depth=0):
    name, attrs, kids = node
    a = ''.join(f' {k}={quoteattr(v)}' for k, v in attrs)
    pad = '  ' * depth
    if kids:
        out.append(f'{pad}<{name}{a}>')
        for k in kids: emit(k, out, depth + 1)
        out.append(f'{pad}</{name}>')
    else:
        out.append(f'{pad}<{name}{a}/>')


def main():
    out = []
    emit(parse(sys.argv[1]), out)
    text = '\n'.join(out) + '\n'
    if len(sys.argv) > 2: open(sys.argv[2], 'w', encoding='utf-8').write(text)
    else: sys.stdout.write(text)


if __name__ == '__main__':
    main()
