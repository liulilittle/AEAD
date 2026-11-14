#!/usr/bin/env python3
"""apply_sp241.py -- idempotently land the SP241 SVE2 SHA-256 test deliverables.

RECONSTRUCTED 2026-11-12. This is NOT the verbatim 2026-11-13 original (lost
in the .opencode reset); it re-creates the three required edits from spec.

Usage:  python3 apply_sp241.py [AEAD_ROOT]      (default /mnt/f/AEAD)

Actions (each prints OK on change, SKIP on already-present; second run is a
no-op with byte-identical files):
  A  copy test_arm_sve2_sha256.c -> $ROOT/tests/arm/test_arm_sve2_sha256.c
  B  insert the sve2 sha256 prototype into src/arm/aead_arm_internal.h
  C  insert 4 ctest entries into tests/arm/CMakeLists.txt before the endif()
     of the arm_sve2_chacha20_no_sve_cpu block

Standard library only; no third-party dependencies.
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_ROOT = "/mnt/f/AEAD"

PROTOTYPE = (
    "void aead_arm_sve2_sha256_blocks(uint8_t state[32], "
    "const uint8_t *data, size_t nblocks);"
)
HEADER_ANCHOR = "int aead_arm_sve2_available(void);"
DECL_MARKER = "aead_arm_sve2_sha256_blocks"
CMAKE_MARKER = "add_test(NAME arm_sve2_sha256"
CMAKE_BLOCK_ANCHOR = "arm_sve2_chacha20_no_sve_cpu"
CMAKE_ENDIF = "    endif()"

CMAKE_ENTRIES = """\
    aead_add_test(arm_sve2_sha256
        SOURCES test_arm_sve2_sha256.c
        LINK_LIBS aead)

    add_test(NAME arm_sve2_sha256_force_sve
        COMMAND test_arm_sve2_sha256)
    set_tests_properties(arm_sve2_sha256_force_sve PROPERTIES
        ENVIRONMENT "QEMU_CPU=max;AEAD_SVE2_TEST_REQUIRE=1")

    add_test(NAME arm_sve2_sha256_no_sve_cpu
        COMMAND test_arm_sve2_sha256)
    set_tests_properties(arm_sve2_sha256_no_sve_cpu PROPERTIES
        ENVIRONMENT "QEMU_CPU=cortex-a53")

    add_test(NAME arm_sve2_sha256_gate_closed
        COMMAND test_arm_sve2_sha256)
    set_tests_properties(arm_sve2_sha256_gate_closed PROPERTIES
        ENVIRONMENT "AEAD_ARM_DISABLE_SVE2=1")
"""


def read(path):
    with open(path, "r", encoding="utf-8", newline="") as fh:
        return fh.read()


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="") as fh:
        fh.write(text)


def action_a(root):
    src = os.path.join(HERE, "test_arm_sve2_sha256.c")
    dst = os.path.join(root, "tests", "arm", "test_arm_sve2_sha256.c")
    if os.path.exists(dst):
        print("SKIP A: %s already exists (not overwritten)" % dst)
        return
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(src, dst)
    print("OK   A: copied test_arm_sve2_sha256.c -> %s" % dst)


def action_b(root):
    path = os.path.join(root, "src", "arm", "aead_arm_internal.h")
    text = read(path)
    if DECL_MARKER in text:
        print("SKIP B: %s already declared in %s" % (DECL_MARKER, path))
        return
    if HEADER_ANCHOR not in text:
        raise SystemExit("ABORT B: anchor %r not found in %s" % (HEADER_ANCHOR, path))
    nl = "\r\n" if "\r\n" in text else "\n"
    anchored = HEADER_ANCHOR
    repl = anchored + nl + PROTOTYPE
    new_text = text.replace(anchored, repl, 1)
    write(path, new_text)
    print("OK   B: inserted prototype after %r" % HEADER_ANCHOR)


def action_c(root):
    path = os.path.join(root, "tests", "arm", "CMakeLists.txt")
    text = read(path)
    if CMAKE_MARKER in text:
        print("SKIP C: %s entries already present in %s" % (CMAKE_MARKER, path))
        return
    if CMAKE_BLOCK_ANCHOR not in text:
        raise SystemExit("ABORT C: block anchor %r not found" % CMAKE_BLOCK_ANCHOR)
    nl = "\r\n" if "\r\n" in text else "\n"
    lines = text.splitlines(keepends=True)
    anchor_idx = None
    for i, line in enumerate(lines):
        if CMAKE_BLOCK_ANCHOR in line:
            anchor_idx = i
            break
    endif_idx = None
    for j in range(anchor_idx + 1, len(lines)):
        if lines[j].rstrip("\r\n") == CMAKE_ENDIF.rstrip("\r\n"):
            endif_idx = j
            break
    if endif_idx is None:
        raise SystemExit("ABORT C: %r after block anchor not found" % CMAKE_ENDIF)
    entries = CMAKE_ENTRIES.replace("\n", nl)
    lines.insert(endif_idx, entries + nl)
    write(path, "".join(lines))
    print("OK   C: inserted 4 ctest entries before %r (line %d)"
          % (CMAKE_ENDIF, endif_idx + 1))


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_ROOT
    print("apply_sp241.py: AEAD_ROOT=%s" % root)
    action_a(root)
    action_b(root)
    action_c(root)
    print("== done. Next: run .opencode/sp241-recovery/run_sp241_checks.sh ==")


if __name__ == "__main__":
    main()
