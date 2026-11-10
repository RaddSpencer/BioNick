"""List or extract Bionic Commando Rearmed's quick.bundle (Diesel "BNDL" version 2).

Layout: "BNDL", u32 version 2, u32 directory size, u32 0, then a directory tree of tokens:
  01 <u8> <name\0>                         enter directory
  02 <u64 offset> <u32 size> <u8 flags> <name\0>   file (flags 1 = stored as is; others unseen so far)
  03                                        leave directory
  00                                        end of the directory
usage: python bundle.py <quick.bundle> list
       python bundle.py <quick.bundle> extract <outdir> [substring filter]
"""
import os, struct, sys

def entries(path):
    with open(path, 'rb') as f:
        head = f.read(16)
        assert head[:4] == b'BNDL', head[:4]
        count = struct.unpack_from('<I', head, 8)[0]   # size of the directory tree in bytes (it ends with a 00 token)
        d = f.read(64 << 20)
    p, stack, n = 0, [], 0
    while p < len(d) and d[p] != 0:
        t = d[p]
        if t == 1:
            e = d.index(b'\0', p + 2); stack.append(d[p + 2:e].decode('latin-1')); p = e + 1
        elif t == 2:
            off, size, fl = struct.unpack_from('<QIB', d, p + 1)
            e = d.index(b'\0', p + 14)
            yield '/'.join(stack + [d[p + 14:e].decode('latin-1')]), off, size, fl
            p = e + 1; n += 1
        elif t == 3:
            if stack: stack.pop()
            p += 1
        else:
            raise SystemExit(f'unknown token {t:#x} at {p + 16:#x}')

def main():
    path, cmd = sys.argv[1], sys.argv[2]
    if cmd == 'list':
        for name, off, size, fl in entries(path): print(f'{off:10X} {size:10d} {fl} {name}')
    elif cmd == 'extract':
        out, flt = sys.argv[3], (sys.argv[4] if len(sys.argv) > 4 else '')
        with open(path, 'rb') as f:
            for name, off, size, fl in entries(path):
                if flt not in name: continue
                f.seek(off); data = f.read(size)
                dst = os.path.join(out, *name.split('/'))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                open(dst, 'wb').write(data)

if __name__ == '__main__':
    main()
