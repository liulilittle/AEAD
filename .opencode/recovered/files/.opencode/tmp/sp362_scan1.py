#!/usr/bin/env python3
# SP362: verify aead_backend_name <-> aead_backend_from_name round-trip.
# Parse the name switch from aead_core.c and the parse table from aead_cpu.c,
# then check every name produced by name() parses back to the same backend.
import io, os, re
ROOT = '/mnt/f/AEAD'
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
cpu = io.open(os.path.join(ROOT, 'src/core/aead_cpu.c'), encoding='utf-8', errors='replace').read()

# name(): case AEAD_BACKEND_X: return "str";
sw = re.search(r'aead_backend_name\(aead_backend backend\)\s*\{(.*?)\n\}', core, re.S)
name_map = {}
for m in re.finditer(r'case\s+(AEAD_BACKEND_\w+)\s*:\s*return\s*"([^"]*)"', sw.group(1)):
    name_map[m.group(1)] = m.group(2)
print('name() entries: %d' % len(name_map))
for k, v in sorted(name_map.items()):
    print('  %-28s -> "%s"' % (k, v))

# parse table: { "str", AEAD_BACKEND_X }
tbl = re.search(r'aead_parse_backend.*?table\[\]\s*=\s*\{(.*?)\};', cpu, re.S)
parse_map = {}
for m in re.finditer(r'\{\s*"([^"]*)"\s*,\s*(AEAD_BACKEND_\w+)\s*\}', tbl.group(1)):
    parse_map[m.group(1)] = m.group(2)
print()
print('parse table entries: %d' % len(parse_map))

# round-trip: for each backend, name() must parse back to itself
bad = []
for be, nm in name_map.items():
    got = parse_map.get(nm)
    if got != be:
        bad.append((be, nm, got))
print()
print('round-trip failures: %d' % len(bad))
for be, nm, got in bad:
    print('  %s -> "%s" -> %s (expected %s)' % (be, nm, got, be))

# parse table names not produced by name() (aliases) - informational
aliases = [(nm, be) for nm, be in parse_map.items() if nm not in name_map.values()]
print()
print('aliases not in name() output: %d' % len(aliases))
for nm, be in sorted(aliases):
    print('  "%s" -> %s' % (nm, be))

