#!/usr/bin/env python3
# SP353: does aead_memxor handle partial overlap (dst < src < dst+len)?
# The loop is forward: dst[i] ^= src[i]. If src is ahead of dst and they overlap,
# the XOR still works because each byte is read before written (src[i] read,
# then dst[i] written). But if src < dst (src behind), dst[i] is written before
# src[i+delta] is read -> corruption.
# However: the API likely requires non-overlapping (like memmove vs memcpy).
# Check the contract: aead_ranges_overlap exists for validation.
print('Forward loop: dst[i] ^= src[i].')
print('If src is AHEAD of dst (dst < src < dst+len): src[i] read before dst[i] written -> OK.')
print('If src is BEHIND dst (src < dst < src+len): dst[i] written, then src[i+delta] read (corrupted) -> WRONG.')
print()
print('Mitigation: callers must use aead_ranges_overlap to reject overlap, or the API')
print('documents non-overlap. Check the header contract.')

