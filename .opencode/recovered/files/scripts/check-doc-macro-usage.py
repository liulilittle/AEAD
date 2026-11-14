#!/usr/bin/env python3
# SP259: report public macros that are defined but used nowhere outside their
# own header.
#
# This is deliberately a REPORT, not a failure: an unused public macro may be
# intentional API surface (a caller could use it tomorrow), so removing it on
# this evidence alone would be wrong.  What the report buys is that the next
# person to touch the API sees the dead weight.
#
# Exclusions:
#   - header guards (`..._H`, `AEAD_H_INCLUDED`) -- never meant to be used;
#   - macros whose name appears in docs/ -- documenting it IS a use.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

SOURCE_DIRS = ['src', 'tests', 'bench', 'examples']

# Macros that are intentionally part of the public API surface even though no
# in-tree caller uses them yet.  Each entry needs a reason; an entry without a
# reason is a bug in this list.  SP260 reviewed all ten: every one sits in an
# actively-used header next to used siblings (20/25, 11/13, 15/18, 43/44, 25/26
# used) and documents a real limit a caller needs (HKDF output bound, TLS HRR
# random length, ARIA key bounds, context alignment).
WHITELIST = {
    'AEAD_AES_BCAST_BYTES':
        'expanded-key stride for AVX-512 pre-broadcast; ABI-stable size',
    'AEAD_ARIA_KEY_PAD_BYTES':
        'pad that makes sizeof(aead_aria_key) == AEAD_ARIA_KEY_ALIGN * 35',
    'AEAD_ARIA_MAX_KEY_SIZE':
        'counterpart to AEAD_ARIA_MIN_KEY_SIZE; caller-facing key bound',
    'AEAD_HKDF_MAX_OUT_BYTES':
        'RFC 5869 L bound over every supported digest; caller buffer sizing',
    'AEAD_HMAC_CTX_ALIGN':
        'alignment half of the HMAC context contract (BYTES is used)',
    """Yield (relpath, text) for every source and doc file."""
        'RFC 8439 key size; caller-facing constant',
        for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        'RFC 8439 tag size; caller-facing constant',
                           if d not in ('CMakeFiles', '.git', 'backups')]
        'alignment half of the TLS 1.3 schedule context contract',
                if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
        'RFC 8446 s.4.1.3 HRR random length; caller-facing constant',
                p = os.path.join(dirpath, fn)
        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',
                    yield os.path.relpath(p, ROOT), io.open(p, encoding='utf-8',
                                                            errors='replace').read()
                except Exception:
                    continue
    defs = {}
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
    defs = macro_defs()
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]*)', txt):
    for name, where in sorted(defs.items()):
            if name.endswith('_H') or name.endswith('_INCLUDED'):
                continue
            defs.setdefault(name, []).append((f, m.group(2).strip()))
    return defs


def all_text():
    """Yield (relpath, text) for every source, header and doc file.

    This script's own WHITELIST mentions every whitelisted macro by name, so the
    DIFFERENT public header is used, and a scan that skipped include/ would
    report it as dead API.  (Each macro's OWN header is skipped by the caller,
    for base in SOURCE_DIRS + ['docs', 'scripts']:
        for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
    This script's own WHITELIST mentions every whitelisted macro by name, so the
                           if d not in ('CMakeFiles', '.git', 'backups')]
            for fn in filenames:
                if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
        for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
            dirnames[:] = [d for d in dirnames
                           if d not in ('CMakeFiles', '.git', 'backups')]
            for fn in filenames:
                if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                    yield os.path.relpath(p, ROOT), io.open(p, encoding='utf-8',
                                                            errors='replace').read()
                if os.path.abspath(p) == os.path.abspath(__file__):
                        os.path.join(ROOT, 'scripts/check-doc-orphans.py')):
                # check-doc-orphans.py lists the same whitelisted macros in
                # its KNOWN table, so it must be excluded for the same reason
                    yield os.path.relpath(p, ROOT), io.open(p, encoding='utf-8',
                                                            errors='replace').read()
                        os.path.join(ROOT, 'scripts/check-doc-orphans.py')):
            if os.path.basename(rel) == hdr:
                continue
                    yield os.path.relpath(p, ROOT), io.open(p, encoding='utf-8',
                                                            errors='replace').read()
                except Exception:
    texts = list(all_text())
            unused.append((name, hdr, where[0][1]))
    unused = []
    print('=== public macros used nowhere outside their own header: %d ==='
        hdr = where[0][0]
    for name, hdr, val in unused:
        print('  %-34s %-22s %s' % (name, hdr, val[:44]))
            if os.path.basename(rel) == hdr:
    print('NOTE: this is a report, not a failure. An unused public macro may be')
    print('intentional API surface; remove it only with a reason.')
                used = True
        for rel, txt in texts:
            if os.path.basename(rel) == hdr:
            unused.append((name, hdr, where[0][1]))
            if re.search(r'\b%s\b' % re.escape(name), txt):
    # Every whitelisted entry MUST still exist and still be unused; a whitelist
    # entry for a macro that gained a caller is stale and must be removed.
    # Every entry MUST also carry a non-empty reason: a whitelist without a
    # reason is a silent exemption, and the reason is the whole point of the
        if name not in defs:
    # Every whitelisted entry MUST still exist and still be unused; a whitelist
    # entry for a macro that gained a caller is stale and must be removed.
    # Every entry MUST also carry a non-empty reason: a whitelist without a
    # reason is a silent exemption, and the reason is the whole point of the
            print('FAIL whitelist: %s has an empty reason' % name)
        for rel, txt in texts:
            if os.path.basename(rel) == hdr:
        reason = WHITELIST[name]
            print('FAIL whitelist: %s is not defined in any header' % name)
            print('FAIL whitelist: %s has an empty reason' % name)
            problems += 1
        hdr = defs[name][0][0]
            print('FAIL whitelist: %s is now USED; drop it from the whitelist'
            print('FAIL whitelist: %s is not defined in any header' % name)
            if os.path.basename(rel) == hdr:
                continue
    print('=== public macros used nowhere outside their own header: %d ==='
                used = True
    for name, hdr, val in unused:
            if os.path.basename(rel) == hdr:
            print('FAIL whitelist: %s is now USED; drop it from the whitelist'
            print('  %-34s %-22s WHITELISTED: %s' % (name, hdr, reason[:40]))
                used = True
            print('  %-34s %-22s (no reason recorded)' % (name, hdr))
    print('=== public macros used nowhere outside their own header: %d ==='
    print('NOTE: this is a report, not a failure. An unused public macro may be')
    print('intentional API surface; remove it only with a reason.')
        reason = WHITELIST.get(name)
        print('RESULT: FAIL -- %d whitelist problem(s)' % problems)
            print('  %-34s %-22s WHITELISTED: %s' % (name, hdr, reason[:40]))
    unexplained = [n for n, _, _ in unused if n not in WHITELIST]
            print('  %-34s %-22s (no reason recorded)' % (name, hdr))
        print('RESULT: PASS -- %d unused macro(s); %d WITHOUT a recorded reason: %s'
    print('NOTE: this is a report, not a failure. An unused public macro may be')
        print('        (a report, not a failure; record a reason or remove them)')
    if problems:
        print('RESULT: PASS -- %d unused macro(s), all whitelisted with a reason'
              % len(unused))
    print('NOTE: this is a report, not a failure. An unused public macro may be')
    print('intentional API surface; remove it only with a reason.')
        print('RESULT: PASS -- %d unused macro(s); %d WITHOUT a recorded reason: %s'
              % (len(unused), len(unexplained), ', '.join(unexplained)))
        print('        (a report, not a failure; record a reason or remove them)')
    unexplained = [n for n, _, _ in unused if n not in WHITELIST]
        print('RESULT: PASS -- %d unused macro(s), all whitelisted with a reason'
        print('RESULT: PASS -- %d unused macro(s); %d WITHOUT a recorded reason: %s'
              % (len(unused), len(unexplained), ', '.join(unexplained)))
        print('        (a report, not a failure; record a reason or remove them)')
    else:
        print('RESULT: PASS -- %d unused macro(s), all whitelisted with a reason'
              % len(unused))
    return 0


if __name__ == '__main__':
    sys.exit(main())
