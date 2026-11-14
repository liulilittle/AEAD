#!/usr/bin/env python3
# SP310: why does >>30 survive?  For v=0: (0-1)>>30 = 0xFFFFFFFF>>30 = 3,
#   3 & 1 = 1 (same as >>31: 1 & 1 = 1).
# For v=1: (1-1)>>30 = 0, 0 & 1 = 0 (same as >>31: 0).
# For v=2: (2-1)>>30 = 1>>30 = 0, 0 & 1 = 0 (same as >>31: 0).
# So for ALL v, (v-1)>>30 & 1 == (v-1)>>31 & 1?  No:
#   v-1 = 2^30: >>30 = 1, &1 = 1; >>31 = 0, &1 = 0.  DIFFERENT!
# So >>30 is NOT equivalent.  Why did the test survive?
# Maybe no test exercises v-1 == 2^30 (i.e. v == 2^30 + 1).
print('v-1 = 2^30 case: v = %d' % (2**30 + 1))
print('  >>30 & 1 = %d' % (((2**30) >> 30) & 1))
print('  >>31 & 1 = %d' % (((2**30) >> 31) & 1))

