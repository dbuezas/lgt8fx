#!/usr/bin/env python3
"""Make one .hex with a sketch and an optiboot bootloader of this core, to
write both at once with a programmer (avrdude -e -U flash:w:out.hex:i).

    python3 merge_with_bootloader.py sketch.ino.hex bootloader.hex out.hex

The LGT has no boot reset fuse: the reset vector (byte 0) must jump to the
bootloader, and the bootloader starts the sketch through vector 26 (byte
0x68), or through the WDT vector (byte 0x18) if vector 26 holds no jmp.
When the bootloader receives a sketch over serial it moves the sketch's
reset jump there itself; this script does the same to the files. (Joining
the two files as they are does not work: both have code at byte 0. That
is why the IDE's *.with_bootloader.hex is turned off for this core.)
"""
import sys

def load(path):
    mem, base = {}, 0
    for line in open(path):
        line = line.strip()
        if not line.startswith(':'):
            continue
        b = bytes.fromhex(line[1:])
        kind = b[3]
        if kind == 0:
            addr = base + (b[1] << 8 | b[2])
            for i in range(b[0]):
                mem[addr + i] = b[4 + i]
        elif kind == 2:
            base = (b[4] << 8 | b[5]) << 4
        elif kind == 4:
            base = (b[4] << 8 | b[5]) << 16
    return mem

def save(mem, path):
    out, addrs = [], sorted(mem)
    i = 0
    while i < len(addrs):
        start = addrs[i]
        data = [mem[start]]
        while i + 1 < len(addrs) and addrs[i + 1] == start + len(data) and len(data) < 16:
            i += 1
            data.append(mem[addrs[i]])
        i += 1
        rec = bytes([len(data), start >> 8, start & 0xff, 0] + data)
        out.append(':' + rec.hex().upper() + '%02X' % (-sum(rec) & 0xff))
    out.append(':00000001FF')
    open(path, 'w').write('\n'.join(out) + '\n')

def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    sketch, boot = load(sys.argv[1]), load(sys.argv[2])
    boot_start = min(a for a in boot if a >= 4)
    if any(boot.get(a) != b for a, b in zip(range(4), (0x0c, 0x94))) or not all(a in boot for a in range(4)):
        sys.exit('the bootloader file has no jmp at byte 0: not an optiboot of this core?')
    if not all(sketch.get(a) is not None for a in range(4)) or sketch[0] != 0x0c or sketch[1] != 0x94:
        sys.exit('the sketch has no jmp at its reset vector')
    if max(sketch) >= boot_start:
        sys.exit('the sketch (up to 0x%04x) overlaps the bootloader (from 0x%04x)' % (max(sketch), boot_start))
    # Same choice as the bootloader: vector 26 if it holds a jmp (0x94 in its
    # second byte), else the WDT vector.
    new = 0x68 if sketch.get(0x69) == 0x94 else 0x18
    for i in range(4):
        sketch[new + i] = sketch[i]
        sketch[i] = boot[i]
    for a, v in boot.items():
        if a >= 4:
            sketch[a] = v
    save(sketch, sys.argv[3])
    print('%s: sketch reset jump moved to 0x%02x, bootloader at 0x%04x' % (sys.argv[3], new, boot_start))

main()
