#include <immintrin.h>

__m512i probe(__m512i idx, const void *tbl)
{
    return _mm512_i32gather_epi32(idx, tbl, 4);
}

