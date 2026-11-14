#!/usr/bin/env python3
# SP428b: count slots in AEAD_SOFT_OPS_INIT vs aead_backend_ops fields.
import io, os, re
ROOT = '/mnt/f/AEAD'

# count fields in aead_backend_ops
p = os.path.join(ROOT, 'src/core/aead_internal.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'typedef struct aead_backend_ops \{(.*?)\} aead_backend_ops;', s, re.S)
body = m.group(1)
fields = re.findall(r'aead_\w+_fn\s+(\w+);', body)
print('aead_backend_ops fields: %d' % len(fields))
print('  %s' % fields)

# count slots in each AEAD_SOFT_OPS_INIT variant
p2 = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
# find all AEAD_SOFT_OPS_INIT definitions
inits = re.findall(r'#define AEAD_SOFT_OPS_INIT\s*(.*?)(?=\n\n|\n#else|\n#endif)', s2, re.S)
print()
print('AEAD_SOFT_OPS_INIT variants: %d' % len(inits))
for i, init in enumerate(inits):
    # remove line continuations
    flat = init.replace('\\\n', ' ')
    slots = [x.strip() for x in flat.split(',') if x.strip()]
    print('  variant %d: %d slots, NULL: %d, non-NULL: %d' % (
        i, len(slots), sum(1 for x in slots if x == 'NULL'), sum(1 for x in slots if x != 'NULL')))

