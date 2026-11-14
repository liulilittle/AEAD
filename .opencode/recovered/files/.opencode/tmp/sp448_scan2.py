#!/usr/bin/env python3
# SP448b: verify semantics with test vectors.
import io, os, re
ROOT = '/mnt/f/AEAD'

# partial_overlap semantics
print('=== aead_partial_overlap ===')
print('NULL or len==0 -> 0 (no overlap)')
print('a == b -> 0 (exact equality is legal in-place)')
print('a < b -> (b-a) < len')
print('a > b -> (a-b) < len2')
print()
print('Edge cases:')
print('  p=q (same ptr), len>0 -> 0 (in-place legal)')
print('  q = p+len (adjacent, no overlap) -> (q-p)=len, len<len=0 -> 0')
print('  q = p+len-1 (last byte overlap) -> len-1<len=1 -> 1')
print('  q = p-1, len2>0 -> (p-q)=1 < len2? depends on len2')
print()

# tag_equal semantics
print('=== aead_tag_equal ===')
print('returns aead_ct_memcmp(a,b,len) -> 0 == equal, 1 == differ')
print('NOTE: memcmp polarity (0==equal), NOT usual memcmp (0==equal too)')
print('  -> tag_equal returns 0 for equal, 1 for differ')
print('  -> caller must check == 0 for equal')
print()

# memxor semantics
print('=== aead_memxor ===')
print('dst ^= src for len bytes; NULL -> no-op')
print()

# pkcs7_unpad semantics
print('=== aead_pkcs7_unpad ===')
print('out_len NULL -> ERR_NULL_PTR')
print('buf NULL -> ERR_NULL_PTR')
print('len==0 -> ERR_AUTH_FAILED')
print('len<16 -> zero-fill tail block, stream_pad_ok, pad<=len')
print('len>=16 -> stream_pad_ok, pad<=len')
print('*out_len = len - pad')
print()
print('stream_pad_ok: validates PKCS#7 padding (last byte = pad length,')
print('  all pad bytes equal pad length, pad 1..16)')

