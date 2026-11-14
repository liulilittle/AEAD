#!/usr/bin/env python3
"""Extract guest instruction bytes from a QEMU `-d in_asm` log.

QEMU 8.2 built without libcapstone emits blocks like:

    ----------------
    IN:
    0x2aaaab2cb540:
    OBJD-T: 4889e7e8880c0000

i.e. only the raw bytes of each translated block, with no disassembly text.
This helper concatenates those bytes with 0xcc (INT3, a single-byte
instruction) as a separator so that a linear disassembler restarts cleanly at
every block boundary.

Usage:
    qemu_inasm_bytes.py <log> <out.bin>
    qemu_inasm_bytes.py --count <log>

Exit status: 0 on success, 1 when the log contains no instruction bytes.
"""
import re
import sys

BYTE_LINE = re.compile(r"^OBJD-T:\s*([0-9a-fA-F]+)\s*$")
HEX_LINE = re.compile(r"^\s*0x[0-9a-fA-F]+:\s+([0-9a-fA-F ]+)$")


def extract(path):
    blocks = []
    current = bytearray()
    saw_bytes = False

    with open(path, "r", errors="replace") as fh:
        for line in fh:
            line = line.rstrip("\n")
            m = BYTE_LINE.match(line)
            if m:
                current.extend(bytes.fromhex(m.group(1)))
                saw_bytes = True
                continue
            if line.startswith("IN:"):
                if current:
                    blocks.append(bytes(current))
                    current = bytearray()
                continue
            # Older/capstone-enabled builds put the disassembly text on a line
            # that starts with an address. Those lines are ignored here; the
            # shell script greps them directly when present.
            if not saw_bytes:
                m = HEX_LINE.match(line)
                if m:
                    raw = m.group(1).replace(" ", "")
                    if raw:
                        current.extend(bytes.fromhex(raw))
                        saw_bytes = True
    if current:
        blocks.append(bytes(current))
    return blocks


def main(argv):
    if len(argv) == 3 and argv[1] == "--count":
        blocks = extract(argv[2])
        print(len(blocks))
        return 0 if blocks else 1

    if len(argv) != 3:
        sys.stderr.write(__doc__)
        return 2

    blocks = extract(argv[1])
    if not blocks:
        sys.stderr.write("no instruction bytes found in %s\n" % argv[1])
        return 1

    sep = b"\xcc" * 16
    with open(argv[2], "wb") as out:
        for blk in blocks:
            out.write(blk)
            out.write(sep)

    total = sum(len(b) for b in blocks)
    sys.stderr.write("blocks=%d bytes=%d\n" % (len(blocks), total))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
