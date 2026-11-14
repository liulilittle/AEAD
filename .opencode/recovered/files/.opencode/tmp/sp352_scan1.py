#!/usr/bin/env python3
# SP352: does the len==0-before-NULL ordering leak via timing?
# The function returns 0 for len==0 regardless of NULL, and 1 for NULL+len>0.
# The ORDER of checks affects only WHICH path returns, not the value for a
# given (ptr, len) -- but a timing attack could distinguish len==0 from
# NULL+len>0. However, len is not secret (it's the tag length), so no leak.
print('len is a public parameter (tag length), not secret.')
print('The check order (len==0 first) does not leak secret data.')
print()
print('Branches:')
print('  len==0 -> return 0 (no deref)')
print('  len>0 && (NULL||NULL) -> return 1 (no deref)')
print('  len>0 && both non-NULL -> loop len times')
print()
print('The loop count depends only on len (public). No secret-dependent branch.')

