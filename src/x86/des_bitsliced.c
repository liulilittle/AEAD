/*
 * des_bitsliced.c -- bitsliced DES and DES-EDE3, 128 blocks in parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/des_soft.c is a bit-at-a-time permutation
 * engine: every IP/FP/E/P step shifts a 64-bit word once per output bit, so a
 * single 3DES block costs on the order of 1,500 shifts and the measured rate
 * is ~730 cycles/byte at 8 KiB, 12-13.7x slower than OpenSSL.  DES is a
 * textbook bitslicing target: in a bit-plane representation every permutation
 * (IP, FP, E, P) is free -- it only renames which register holds which bit --
 * and the only real work is the eight 6-to-4 S-boxes, which can be evaluated
 * as Boolean circuits over AND/OR/XOR/ANDN instead of table lookups.
 *
 * LAYOUT
 * ------
 * A group is 128 blocks.  Each XMM register holds two 64-bit words; word 0
 * carries one bit of blocks 0..63 and word 1 carries the same bit of blocks
 * 64..127.  Thus one register is two independent 64-lane bitslices, and every
 * circuit gate handles 128 blocks at once.  The 64x64 bit-matrix transpose
 * that converts block-major bytes into planes is the classic six-stage
 * butterfly; it is done twice per group (one per 64-lane half).
 *
 * The S-box circuits are the standard-gate expressions from John the Ripper's
 * src/nonstd.c (Roman Rusakov / Solar Designer, Openwall), selected for the
 * x86-64 SSE2 configuration (andn=0, triop=0, regs=16, latency=2).  They are
 * mathematical formulas and free for reuse; the generated bodies below are
 * pinned by tests/x86/test_des_bitsliced.c against all 64 inputs of every
 * FIPS 46-3 S-box, with different data in every lane.
 *
 * KEY ORDER
 * ---------
 * DES-EDE3 is the NIST CAVP / OpenSSL composition C = E_{K3}(D_{K2}(E_{K1}(P)))
 * (K1 innermost).  The three DES invocations share one block, and the IP/FP of
 * consecutive invocations cancel (FP = IP^-1), so the kernel applies IP once,
 * runs 48 Feistel rounds with the schedules [K1 forward, K2 reverse, K3
 * forward] for encryption (the reverse for decryption), and applies FP once.
 * This is algebraically identical to calling the single-DES core three times
 * and is checked against the portable kernel and OpenSSL.
 *
 * SECURITY: the kernel is branch-free and touches no data-dependent table, so
 * it also removes the cache-timing leakage the portable S-box tables have.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <emmintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Bitsliced type and gate macros                                      */
/* ------------------------------------------------------------------ */

typedef __m128i vtype;

/* The generated S-box bodies are `MAYBE_INLINE static void`. */
#define MAYBE_INLINE

/* vandn(d, a, b) computes d = a & ~b.  SSE2 PANDN is ~a & b, so swap. */
#define vandn(d, a, b) d = _mm_andnot_si128((b), (a))
#define vxor(d, a, b)  d = _mm_xor_si128((a), (b))
#define vor(d, a, b)   d = _mm_or_si128((a), (b))
#define vand(d, a, b)  d = _mm_and_si128((a), (b))
#define vnot(d, a)     d = _mm_xor_si128((a), _mm_set1_epi32(-1))

/* ------------------------------------------------------------------ */
/* S-box circuits (generated from John the Ripper src/nonstd.c)        */
/* ------------------------------------------------------------------ */
/*
 * Gate counts of the selected variants: 49 44 46 33 48 46 46 41, average
 * 44.125 two-input gates per S-box.  Each gate is one SSE2 instruction
 * (PANDN/PXOR/POR/PAND), so an S-box costs at most 49 instructions for 128
 * blocks.  The circuits write their four outputs directly; the caller does
 * not have to clear them first.
 */

MAYBE_INLINE static void
bs_s1(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x55005500, x5A0F5A0F, x3333FFFF, x66666666, x22226666, x2D2D6969,
	    x25202160;
	vtype x00FFFF00, x33CCCC33, x4803120C, x2222FFFF, x6A21EDF3, x4A01CC93;
	vtype x5555FFFF, x7F75FFFF, x00D20096, x7FA7FF69;
	vtype x0A0A0000, x0AD80096, x00999900, x0AD99996;
	vtype x22332233, x257AA5F0, x054885C0, xFAB77A3F, x2221EDF3, xD89697CC;
	vtype x05B77AC0, x05F77AD6, x36C48529, x6391D07C, xBB0747B0;
	vtype x4C460000, x4EDF9996, x2D4E49EA, xBBFFFFB0, x96B1B65A;
	vtype x5AFF5AFF, x52B11215, x4201C010, x10B0D205;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vandn(x55005500, a1, a5);
	vxor(x5A0F5A0F, a4, x55005500);
	vor(x3333FFFF, a3, a6);
	vxor(x66666666, a1, a3);
	vand(x22226666, x3333FFFF, x66666666);
	vxor(x2D2D6969, a4, x22226666);
	vandn(x25202160, x2D2D6969, x5A0F5A0F);

	vxor(x00FFFF00, a5, a6);
	vxor(x33CCCC33, a3, x00FFFF00);
	vandn(x4803120C, x5A0F5A0F, x33CCCC33);
	vor(x2222FFFF, a6, x22226666);
	vxor(x6A21EDF3, x4803120C, x2222FFFF);
	vandn(x4A01CC93, x6A21EDF3, x25202160);

	vor(x5555FFFF, a1, a6);
	vor(x7F75FFFF, x6A21EDF3, x5555FFFF);
	vandn(x00D20096, a5, x2D2D6969);
	vxor(x7FA7FF69, x7F75FFFF, x00D20096);

	vandn(x0A0A0000, a4, x5555FFFF);
	vxor(x0AD80096, x00D20096, x0A0A0000);
	vandn(x00999900, x00FFFF00, x66666666);
	vor(x0AD99996, x0AD80096, x00999900);

	vandn(x22332233, a3, x55005500);
	vxor(x257AA5F0, x5A0F5A0F, x7F75FFFF);
	vandn(x054885C0, x257AA5F0, x22332233);
	vnot(xFAB77A3F, x054885C0);
	vand(x2221EDF3, x3333FFFF, x6A21EDF3);
	vxor(xD89697CC, xFAB77A3F, x2221EDF3);
	vandn(x20, x7FA7FF69, a2);
	vxor(x21, x20, xD89697CC);
	*out3 = x21;

	vxor(x05B77AC0, x00FFFF00, x054885C0);
	vor(x05F77AD6, x00D20096, x05B77AC0);
	vxor(x36C48529, x3333FFFF, x05F77AD6);
	vxor(x6391D07C, a1, x36C48529);
	vxor(xBB0747B0, xD89697CC, x6391D07C);
	vor(x00, x25202160, a2);
	vxor(x01, x00, xBB0747B0);
	*out1 = x01;

	vxor(x4C460000, x3333FFFF, x7F75FFFF);
	vor(x4EDF9996, x0AD99996, x4C460000);
	vxor(x2D4E49EA, x6391D07C, x4EDF9996);
	vor(xBBFFFFB0, x00FFFF00, xBB0747B0);
	vxor(x96B1B65A, x2D4E49EA, xBBFFFFB0);
	vor(x10, x4A01CC93, a2);
	vxor(x11, x10, x96B1B65A);
	*out2 = x11;

	vor(x5AFF5AFF, a5, x5A0F5A0F);
	vandn(x52B11215, x5AFF5AFF, x2D4E49EA);
	vand(x4201C010, x4A01CC93, x6391D07C);
	vxor(x10B0D205, x52B11215, x4201C010);
	vor(x30, x10B0D205, a2);
	vxor(x31, x30, x0AD99996);
	*out4 = x31;
}


MAYBE_INLINE static void
bs_s2(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x33CC33CC;
	vtype x55550000, x00AA00FF, x33BB33FF;
	vtype x33CC0000, x11441144, x11BB11BB, x003311BB;
	vtype x00000F0F, x336600FF, x332200FF, x332200F0;
	vtype x0302000F, xAAAAAAAA, xA9A8AAA5, x33CCCC33, x33CCC030, x9A646A95;
	vtype x00333303, x118822B8, xA8208805, x3CC3C33C, x94E34B39;
	vtype x0331330C, x3FF3F33C, xA9DF596A, xA9DF5F6F, x962CAC53;
	vtype xA9466A6A, x3DA52153, x29850143, x33C0330C, x1A45324F;
	vtype x0A451047, xBBDFDD7B, xB19ACD3C;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vxor(x33CC33CC, a2, a5);

	vandn(x55550000, a1, a6);
	vandn(x00AA00FF, a5, x55550000);
	vor(x33BB33FF, a2, x00AA00FF);

	vandn(x33CC0000, x33CC33CC, a6);
	vand(x11441144, a1, x33CC33CC);
	vxor(x11BB11BB, a5, x11441144);
	vandn(x003311BB, x11BB11BB, x33CC0000);

	vand(x00000F0F, a3, a6);
	vxor(x336600FF, x00AA00FF, x33CC0000);
	vand(x332200FF, x33BB33FF, x336600FF);
	vandn(x332200F0, x332200FF, x00000F0F);

	vand(x0302000F, a3, x332200FF);
	vnot(xAAAAAAAA, a1);
	vxor(xA9A8AAA5, x0302000F, xAAAAAAAA);
	vxor(x33CCCC33, a6, x33CC33CC);
	vandn(x33CCC030, x33CCCC33, x00000F0F);
	vxor(x9A646A95, xA9A8AAA5, x33CCC030);
	vandn(x10, a4, x332200F0);
	vxor(x11, x10, x9A646A95);
	*out2 = x11;

	vandn(x00333303, a2, x33CCC030);
	vxor(x118822B8, x11BB11BB, x00333303);
	vandn(xA8208805, xA9A8AAA5, x118822B8);
	vxor(x3CC3C33C, a3, x33CCCC33);
	vxor(x94E34B39, xA8208805, x3CC3C33C);
	vandn(x00, x33BB33FF, a4);
	vxor(x01, x00, x94E34B39);
	*out1 = x01;

	vxor(x0331330C, x0302000F, x00333303);
	vor(x3FF3F33C, x3CC3C33C, x0331330C);
	vxor(xA9DF596A, x33BB33FF, x9A646A95);
	vor(xA9DF5F6F, x00000F0F, xA9DF596A);
	vxor(x962CAC53, x3FF3F33C, xA9DF5F6F);

	vxor(xA9466A6A, x332200FF, x9A646A95);
	vxor(x3DA52153, x94E34B39, xA9466A6A);
	vand(x29850143, xA9DF5F6F, x3DA52153);
	vand(x33C0330C, x33CC33CC, x3FF3F33C);
	vxor(x1A45324F, x29850143, x33C0330C);
	vor(x20, x1A45324F, a4);
	vxor(x21, x20, x962CAC53);
	*out3 = x21;

	vandn(x0A451047, x1A45324F, x118822B8);
	vor(xBBDFDD7B, x33CCCC33, xA9DF596A);
	vxor(xB19ACD3C, x0A451047, xBBDFDD7B);
	vor(x30, x003311BB, a4);
	vxor(x31, x30, xB19ACD3C);
	*out4 = x31;
}


MAYBE_INLINE static void
bs_s3(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x44444444, x0F0FF0F0, x4F4FF4F4, x00FFFF00, x00AAAA00, x4FE55EF4;
	vtype x3C3CC3C3, x3C3C0000, x7373F4F4, x0C840A00;
	vtype x00005EF4, x00FF5EFF, x00555455, x3C699796;
	vtype x000FF000, x55AA55AA, x26D9A15E, x2FDFAF5F, x2FD00F5F;
	vtype x55AAFFAA, x28410014, x000000FF, x000000CC, x284100D8;
	vtype x204100D0, x3C3CC3FF, x1C3CC32F, x4969967A;
	vtype x4CC44CC4, x40C040C0, xC3C33C3C, x9669C396, xD6A98356;
	vtype xD6E9C3D6, x4CEEEEC4, x9A072D12, x001A000B, x9A1F2D1B;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vandn(x44444444, a1, a2);
	vxor(x0F0FF0F0, a3, a6);
	vor(x4F4FF4F4, x44444444, x0F0FF0F0);
	vxor(x00FFFF00, a4, a6);
	vandn(x00AAAA00, x00FFFF00, a1);
	vxor(x4FE55EF4, x4F4FF4F4, x00AAAA00);

	vxor(x3C3CC3C3, a2, x0F0FF0F0);
	vandn(x3C3C0000, x3C3CC3C3, a6);
	vxor(x7373F4F4, x4F4FF4F4, x3C3C0000);
	vandn(x0C840A00, x4FE55EF4, x7373F4F4);

	vand(x00005EF4, a6, x4FE55EF4);
	vor(x00FF5EFF, a4, x00005EF4);
	vand(x00555455, a1, x00FF5EFF);
	vxor(x3C699796, x3C3CC3C3, x00555455);
	vandn(x30, x4FE55EF4, a5);
	vxor(x31, x30, x3C699796);
	*out4 = x31;

	vand(x000FF000, x0F0FF0F0, x00FFFF00);
	vxor(x55AA55AA, a1, a4);
	vxor(x26D9A15E, x7373F4F4, x55AA55AA);
	vor(x2FDFAF5F, a3, x26D9A15E);
	vandn(x2FD00F5F, x2FDFAF5F, x000FF000);

	vor(x55AAFFAA, x00AAAA00, x55AA55AA);
	vandn(x28410014, x3C699796, x55AAFFAA);
	vand(x000000FF, a4, a6);
	vandn(x000000CC, x000000FF, a2);
	vxor(x284100D8, x28410014, x000000CC);

	vand(x204100D0, x7373F4F4, x284100D8);
	vor(x3C3CC3FF, x3C3CC3C3, x000000FF);
	vandn(x1C3CC32F, x3C3CC3FF, x204100D0);
	vxor(x4969967A, a1, x1C3CC32F);
	vand(x10, x2FD00F5F, a5);
	vxor(x11, x10, x4969967A);
	*out2 = x11;

	vandn(x4CC44CC4, x4FE55EF4, a2);
	vandn(x40C040C0, x4CC44CC4, a3);
	vnot(xC3C33C3C, x3C3CC3C3);
	vxor(x9669C396, x55AAFFAA, xC3C33C3C);
	vxor(xD6A98356, x40C040C0, x9669C396);
	vandn(x00, a5, x0C840A00);
	vxor(x01, x00, xD6A98356);
	*out1 = x01;

	vor(xD6E9C3D6, x40C040C0, x9669C396);
	vor(x4CEEEEC4, x00AAAA00, x4CC44CC4);
	vxor(x9A072D12, xD6E9C3D6, x4CEEEEC4);
	vandn(x001A000B, a4, x4FE55EF4);
	vor(x9A1F2D1B, x9A072D12, x001A000B);
	vandn(x20, a5, x284100D8);
	vxor(x21, x20, x9A1F2D1B);
	*out3 = x21;
}

MAYBE_INLINE static void
bs_s4(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x5A5A5A5A, x0F0FF0F0;
	vtype x33FF33FF, x33FFCC00, x0C0030F0, x0C0CC0C0, x0CF3C03F, x5EFBDA7F,
	    x52FBCA0F, x61C8F93C;
	vtype x00C0C03C, x0F0F30C0, x3B92A366, x30908326, x3C90B3D6;
	vtype x33CC33CC, x0C0CFFFF, x379E5C99, x04124C11, x56E9861E, xA91679E1;
	vtype x9586CA37, x8402C833, x84C2C83F, xB35C94A6;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vxor(x5A5A5A5A, a1, a3);
	vxor(x0F0FF0F0, a3, a5);
	vor(x33FF33FF, a2, a4);
	vxor(x33FFCC00, a5, x33FF33FF);
	vandn(x0C0030F0, x0F0FF0F0, x33FFCC00);
	vandn(x0C0CC0C0, x0F0FF0F0, a2);
	vxor(x0CF3C03F, a4, x0C0CC0C0);
	vor(x5EFBDA7F, x5A5A5A5A, x0CF3C03F);
	vandn(x52FBCA0F, x5EFBDA7F, x0C0030F0);
	vxor(x61C8F93C, a2, x52FBCA0F);

	vand(x00C0C03C, x0CF3C03F, x61C8F93C);
	vandn(x0F0F30C0, x0F0FF0F0, x00C0C03C);
	vxor(x3B92A366, x5A5A5A5A, x61C8F93C);
	vandn(x30908326, x3B92A366, x0F0F30C0);
	vxor(x3C90B3D6, x0C0030F0, x30908326);

	vxor(x33CC33CC, a2, a4);
	vor(x0C0CFFFF, a5, x0C0CC0C0);
	vxor(x379E5C99, x3B92A366, x0C0CFFFF);
	vandn(x04124C11, x379E5C99, x33CC33CC);
	vxor(x56E9861E, x52FBCA0F, x04124C11);
	vandn(x00, a6, x3C90B3D6);
	vxor(x01, x00, x56E9861E);
	*out1 = x01;

	vnot(xA91679E1, x56E9861E);
	vandn(x10, x3C90B3D6, a6);
	vxor(x11, x10, xA91679E1);
	*out2 = x11;

	vxor(x9586CA37, x3C90B3D6, xA91679E1);
	vandn(x8402C833, x9586CA37, x33CC33CC);
	vor(x84C2C83F, x00C0C03C, x8402C833);
	vxor(xB35C94A6, x379E5C99, x84C2C83F);
	vor(x20, x61C8F93C, a6);
	vxor(x21, x20, xB35C94A6);
	*out3 = x21;

	vand(x30, a6, x61C8F93C);
	vxor(x31, x30, xB35C94A6);
	*out4 = x31;
}



MAYBE_INLINE static void
bs_s5(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x77777777, x77770000, x22225555, x11116666, x1F1F6F6F;
	vtype x70700000, x43433333, x00430033, x55557777, x55167744, x5A19784B;
	vtype x5A1987B4, x7A3BD7F5, x003B00F5, x221955A0, x05050707, x271C52A7;
	vtype x2A2A82A0, x6969B193, x1FE06F90, x16804E00, xE97FB1FF;
	vtype x43403302, x35CAED30, x37DEFFB7, x349ECCB5, x0B01234A;
	vtype x101884B4, x0FF8EB24, x41413333, x4FF9FB37, x4FC2FBC2;
	vtype x22222222, x16BCEE97, x0F080B04, x19B4E593;
	vtype x5C5C5C5C, x4448184C, x2DDABE71, x6992A63D;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vor(x77777777, a1, a3);
	vandn(x77770000, x77777777, a6);
	vxor(x22225555, a1, x77770000);
	vxor(x11116666, a3, x22225555);
	vor(x1F1F6F6F, a4, x11116666);

	vandn(x70700000, x77770000, a4);
	vxor(x43433333, a3, x70700000);
	vand(x00430033, a5, x43433333);
	vor(x55557777, a1, x11116666);
	vxor(x55167744, x00430033, x55557777);
	vxor(x5A19784B, a4, x55167744);

	vxor(x5A1987B4, a6, x5A19784B);
	vor(x7A3BD7F5, x22225555, x5A1987B4);
	vand(x003B00F5, a5, x7A3BD7F5);
	vxor(x221955A0, x22225555, x003B00F5);
	vand(x05050707, a4, x55557777);
	vxor(x271C52A7, x221955A0, x05050707);

	vandn(x2A2A82A0, x7A3BD7F5, a1);
	vxor(x6969B193, x43433333, x2A2A82A0);
	vxor(x1FE06F90, a5, x1F1F6F6F);
	vandn(x16804E00, x1FE06F90, x6969B193);
	vnot(xE97FB1FF, x16804E00);
	vandn(x20, xE97FB1FF, a2);
	vxor(x21, x20, x5A19784B);
	*out3 = x21;

	vandn(x43403302, x43433333, x003B00F5);
	vxor(x35CAED30, x2A2A82A0, x1FE06F90);
	vor(x37DEFFB7, x271C52A7, x35CAED30);
	vandn(x349ECCB5, x37DEFFB7, x43403302);
	vandn(x0B01234A, x1F1F6F6F, x349ECCB5);

	vand(x101884B4, x5A1987B4, x349ECCB5);
	vxor(x0FF8EB24, x1FE06F90, x101884B4);
	vand(x41413333, x43433333, x55557777);
	vor(x4FF9FB37, x0FF8EB24, x41413333);
	vxor(x4FC2FBC2, x003B00F5, x4FF9FB37);
	vand(x30, x4FC2FBC2, a2);
	vxor(x31, x30, x271C52A7);
	*out4 = x31;

	vxor(x22222222, a1, x77777777);
	vxor(x16BCEE97, x349ECCB5, x22222222);
	vand(x0F080B04, a4, x0FF8EB24);
	vxor(x19B4E593, x16BCEE97, x0F080B04);
	vor(x00, x0B01234A, a2);
	vxor(x01, x00, x19B4E593);
	*out1 = x01;

	vxor(x5C5C5C5C, x1F1F6F6F, x43433333);
	vandn(x4448184C, x5C5C5C5C, x19B4E593);
	vxor(x2DDABE71, x22225555, x0FF8EB24);
	vxor(x6992A63D, x4448184C, x2DDABE71);
	vand(x10, x1F1F6F6F, a2);
	vxor(x11, x10, x6992A63D);
	*out2 = x11;
}



MAYBE_INLINE static void
bs_s6(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x33CC33CC;
	vtype x3333FFFF, x11115555, x22DD6699, x22DD9966, x00220099;
	vtype x00551144, x33662277, x5A5A5A5A, x7B7E7A7F, x59A31CE6;
	vtype x09030C06, x09030000, x336622FF, x3A6522FF;
	vtype x484D494C, x0000B6B3, x0F0FB9BC, x00FC00F9, x0FFFB9FD;
	vtype x5DF75DF7, x116600F7, x1E69B94B, x1668B94B;
	vtype x7B7B7B7B, x411E5984, x1FFFFDFD, x5EE1A479;
	vtype x3CB4DFD2, x004B002D, xB7B2B6B3, xCCC9CDC8, xCC82CDE5;
	vtype x0055EEBB, x5A5AECE9, x0050ECA9, xC5CAC1CE, xC59A2D67;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vxor(x33CC33CC, a2, a5);

	vor(x3333FFFF, a2, a6);
	vand(x11115555, a1, x3333FFFF);
	vxor(x22DD6699, x33CC33CC, x11115555);
	vxor(x22DD9966, a6, x22DD6699);
	vandn(x00220099, a5, x22DD9966);

	vand(x00551144, a1, x22DD9966);
	vxor(x33662277, a2, x00551144);
	vxor(x5A5A5A5A, a1, a3);
	vor(x7B7E7A7F, x33662277, x5A5A5A5A);
	vxor(x59A31CE6, x22DD6699, x7B7E7A7F);

	vand(x09030C06, a3, x59A31CE6);
	vandn(x09030000, x09030C06, a6);
	vor(x336622FF, x00220099, x33662277);
	vxor(x3A6522FF, x09030000, x336622FF);
	vand(x30, x3A6522FF, a4);
	vxor(x31, x30, x59A31CE6);
	*out4 = x31;

	vxor(x484D494C, a2, x7B7E7A7F);
	vandn(x0000B6B3, a6, x484D494C);
	vxor(x0F0FB9BC, a3, x0000B6B3);
	vandn(x00FC00F9, a5, x09030C06);
	vor(x0FFFB9FD, x0F0FB9BC, x00FC00F9);

	vor(x5DF75DF7, a1, x59A31CE6);
	vand(x116600F7, x336622FF, x5DF75DF7);
	vxor(x1E69B94B, x0F0FB9BC, x116600F7);
	vandn(x1668B94B, x1E69B94B, x09030000);
	vor(x20, x00220099, a4);
	vxor(x21, x20, x1668B94B);
	*out3 = x21;

	vor(x7B7B7B7B, a2, x5A5A5A5A);
	vxor(x411E5984, x3A6522FF, x7B7B7B7B);
	vor(x1FFFFDFD, x11115555, x0FFFB9FD);
	vxor(x5EE1A479, x411E5984, x1FFFFDFD);

	vxor(x3CB4DFD2, x22DD6699, x1E69B94B);
	vandn(x004B002D, a5, x3CB4DFD2);
	vnot(xB7B2B6B3, x484D494C);
	vxor(xCCC9CDC8, x7B7B7B7B, xB7B2B6B3);
	vxor(xCC82CDE5, x004B002D, xCCC9CDC8);
	vandn(x10, xCC82CDE5, a4);
	vxor(x11, x10, x5EE1A479);
	*out2 = x11;

	vxor(x0055EEBB, a6, x00551144);
	vxor(x5A5AECE9, a1, x0F0FB9BC);
	vand(x0050ECA9, x0055EEBB, x5A5AECE9);
	vxor(xC5CAC1CE, x09030C06, xCCC9CDC8);
	vxor(xC59A2D67, x0050ECA9, xC5CAC1CE);
	vandn(x00, x0FFFB9FD, a4);
	vxor(x01, x00, xC59A2D67);
	*out1 = x01;
}



MAYBE_INLINE static void
bs_s7(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x0FF00FF0, x3CC33CC3, x00003CC3, x0F000F00, x5A555A55, x00001841;
	vtype x00000F00, x33333C33, x7B777E77, x0FF0F00F, x74878E78;
	vtype x003C003C, x5A7D5A7D, x333300F0, x694E5A8D;
	vtype x0FF0CCCC, x000F0303, x5A505854, x33CC000F, x699C585B;
	vtype x7F878F78, x21101013, x7F979F7B, x30030CC0, x4F9493BB;
	vtype x6F9CDBFB, x0000DBFB, x00005151, x26DAC936, x26DA9867;
	vtype x27DA9877, x27DA438C, x2625C9C9, x27FFCBCD;
	vtype x27FF1036, x27FF103E, xB06B6C44, x97947C7A;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vxor(x0FF00FF0, a4, a5);
	vxor(x3CC33CC3, a3, x0FF00FF0);
	vand(x00003CC3, a6, x3CC33CC3);
	vand(x0F000F00, a4, x0FF00FF0);
	vxor(x5A555A55, a2, x0F000F00);
	vand(x00001841, x00003CC3, x5A555A55);

	vand(x00000F00, a6, x0F000F00);
	vxor(x33333C33, a3, x00000F00);
	vor(x7B777E77, x5A555A55, x33333C33);
	vxor(x0FF0F00F, a6, x0FF00FF0);
	vxor(x74878E78, x7B777E77, x0FF0F00F);
	vandn(x30, a1, x00001841);
	vxor(x31, x30, x74878E78);
	*out4 = x31;

	vandn(x003C003C, a5, x3CC33CC3);
	vor(x5A7D5A7D, x5A555A55, x003C003C);
	vxor(x333300F0, x00003CC3, x33333C33);
	vxor(x694E5A8D, x5A7D5A7D, x333300F0);

	vxor(x0FF0CCCC, x00003CC3, x0FF0F00F);
	vandn(x000F0303, a4, x0FF0CCCC);
	vandn(x5A505854, x5A555A55, x000F0303);
	vxor(x33CC000F, a5, x333300F0);
	vxor(x699C585B, x5A505854, x33CC000F);

	vor(x7F878F78, x0F000F00, x74878E78);
	vand(x21101013, a3, x699C585B);
	vor(x7F979F7B, x7F878F78, x21101013);
	vandn(x30030CC0, x3CC33CC3, x0FF0F00F);
	vxor(x4F9493BB, x7F979F7B, x30030CC0);
	vandn(x00, x4F9493BB, a1);
	vxor(x01, x00, x694E5A8D);
	*out1 = x01;

	vor(x6F9CDBFB, x699C585B, x4F9493BB);
	vand(x0000DBFB, a6, x6F9CDBFB);
	vand(x00005151, a2, x0000DBFB);
	vxor(x26DAC936, x694E5A8D, x4F9493BB);
	vxor(x26DA9867, x00005151, x26DAC936);

	vor(x27DA9877, x21101013, x26DA9867);
	vxor(x27DA438C, x0000DBFB, x27DA9877);
	vxor(x2625C9C9, a5, x26DAC936);
	vor(x27FFCBCD, x27DA438C, x2625C9C9);
	vand(x20, x27FFCBCD, a1);
	vxor(x21, x20, x699C585B);
	*out3 = x21;

	vxor(x27FF1036, x0000DBFB, x27FFCBCD);
	vor(x27FF103E, x003C003C, x27FF1036);
	vnot(xB06B6C44, x4F9493BB);
	vxor(x97947C7A, x27FF103E, xB06B6C44);
	vandn(x10, x97947C7A, a1);
	vxor(x11, x10, x26DA9867);
	*out2 = x11;
}



MAYBE_INLINE static void
bs_s8(vtype a1, vtype a2, vtype a3, vtype a4, vtype a5, vtype a6,
    vtype * out1, vtype * out2, vtype * out3, vtype * out4)
{
	vtype x0C0C0C0C, x0000F0F0, x00FFF00F, x00555005, x00515001;
	vtype x33000330, x77555775, x30303030, x3030CFCF, x30104745, x30555745;
	vtype xFF000FF0, xCF1048B5, x080A080A, xC71A40BF, xCB164CB3;
	vtype x9E4319E6, x000019E6, xF429738C, xF4296A6A, xC729695A;
	vtype xC47C3D2F, xF77F3F3F, x9E43E619, x693CD926;
	vtype xF719A695, xF4FF73FF, x03E6D56A, x56B3803F;
	vtype xF700A600, x61008000, x03B7856B, x62B7056B;
	vtype x00, x01, x10, x11, x20, x21, x30, x31;

	vandn(x0C0C0C0C, a3, a2);
	vandn(x0000F0F0, a5, a3);
	vxor(x00FFF00F, a4, x0000F0F0);
	vand(x00555005, a1, x00FFF00F);
	vandn(x00515001, x00555005, x0C0C0C0C);

	vandn(x33000330, a2, x00FFF00F);
	vor(x77555775, a1, x33000330);
	vandn(x30303030, a2, a3);
	vxor(x3030CFCF, a5, x30303030);
	vand(x30104745, x77555775, x3030CFCF);
	vor(x30555745, x00555005, x30104745);

	vnot(xFF000FF0, x00FFF00F);
	vxor(xCF1048B5, x30104745, xFF000FF0);
	vandn(x080A080A, a3, x77555775);
	vxor(xC71A40BF, xCF1048B5, x080A080A);
	vxor(xCB164CB3, x0C0C0C0C, xC71A40BF);
	vor(x10, x00515001, a6);
	vxor(x11, x10, xCB164CB3);
	*out2 = x11;

	vxor(x9E4319E6, a1, xCB164CB3);
	vand(x000019E6, a5, x9E4319E6);
	vxor(xF429738C, a2, xC71A40BF);
	vxor(xF4296A6A, x000019E6, xF429738C);
	vxor(xC729695A, x33000330, xF4296A6A);

	vxor(xC47C3D2F, x30555745, xF4296A6A);
	vor(xF77F3F3F, a2, xC47C3D2F);
	vxor(x9E43E619, a5, x9E4319E6);
	vxor(x693CD926, xF77F3F3F, x9E43E619);
	vand(x20, x30555745, a6);
	vxor(x21, x20, x693CD926);
	*out3 = x21;

	vxor(xF719A695, x3030CFCF, xC729695A);
	vor(xF4FF73FF, a4, xF429738C);
	vxor(x03E6D56A, xF719A695, xF4FF73FF);
	vxor(x56B3803F, a1, x03E6D56A);
	vand(x30, x56B3803F, a6);
	vxor(x31, x30, xC729695A);
	*out4 = x31;

	vandn(xF700A600, xF719A695, a4);
	vand(x61008000, x693CD926, xF700A600);
	vxor(x03B7856B, x00515001, x03E6D56A);
	vxor(x62B7056B, x61008000, x03B7856B);
	vor(x00, x62B7056B, a6);
	vxor(x01, x00, xC729695A);
	*out1 = x01;
}

/* ------------------------------------------------------------------ */
/* FIPS 46-3 permutation tables                                        */
/* ------------------------------------------------------------------ */
/*
 * Bit numbering is FIPS 46-3: bit 1 is the most significant bit of the
 * 64-bit block and bit 64 the least significant.  The tables are verbatim
 * transcriptions of the same tables in src/soft/des_soft.c.  The kernel's
 * differential tests against the portable implementation pin them.
 */

/* IP: the initial permutation. */
static const uint8_t des_ip[64] = {
    58, 50, 42, 34, 26, 18, 10, 2,
    60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6,
    64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9, 1,
    59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5,
    63, 55, 47, 39, 31, 23, 15, 7
};

/* FP: the final permutation, which is IP^-1. */
static const uint8_t des_fp[64] = {
    40, 8, 48, 16, 56, 24, 64, 32,
    39, 7, 47, 15, 55, 23, 63, 31,
    38, 6, 46, 14, 54, 22, 62, 30,
    37, 5, 45, 13, 53, 21, 61, 29,
    36, 4, 44, 12, 52, 20, 60, 28,
    35, 3, 43, 11, 51, 19, 59, 27,
    34, 2, 42, 10, 50, 18, 58, 26,
    33, 1, 41, 9, 49, 17, 57, 25
};

/* E: the 32 -> 48 expansion of the round function. */
static const uint8_t des_e[48] = {
    32, 1, 2, 3, 4, 5,
    4, 5, 6, 7, 8, 9,
    8, 9, 10, 11, 12, 13,
    12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21,
    20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29,
    28, 29, 30, 31, 32, 1
};

/* P: the 32 -> 32 permutation applied to the S-box output. */
static const uint8_t des_p[32] = {
    16, 7, 20, 21, 29, 12, 28, 17,
    1, 15, 23, 26, 5, 18, 31, 10,
    2, 8, 24, 14, 32, 27, 3, 9,
    19, 13, 30, 6, 22, 11, 4, 25
};

/* ------------------------------------------------------------------ */
/* Bit-matrix transpose                                                */
/* ------------------------------------------------------------------ */
/*
 * Hacker's Delight transpose64: six butterfly stages.  After the call
 * a[i] bit (63-b) is bit (63-i) of the original a[b] (MSB-first plane i of
 * block b).  The transform is an involution, so the same function converts
 * back.  tests/x86/test_des_bitsliced.c checks both the orientation and the
 * round trip with non-broadcast data.
 */
static void transpose64(uint64_t a[64])
{
    int j;
    int k;
    uint64_t m;
    uint64_t t;

    m = 0x00000000ffffffffULL;
    for (j = 32; j != 0; j = j >> 1, m = m ^ (m << j)) {
        for (k = 0; k < 64; k = (k + j + 1) & ~j) {
            t = (a[k] ^ (a[k + j] >> j)) & m;
            a[k] = a[k] ^ t;
            a[k + j] = a[k + j] ^ (t << j);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Round-key masks                                                     */
/* ------------------------------------------------------------------ */
/*
 * The subkey is the same for all 128 blocks, so XORing it into an expanded
 * bit plane is either "leave the plane alone" (key bit 0) or "invert it"
 * (key bit 1).  A mask of all-ones or all-zeros makes that branch-free.  The
 * masks are independent of the data, so they are expanded once per call
 * instead of once per group.
 */
static void set_round_masks(vtype dst[48], uint64_t kv)
{
    int i;

    for (i = 0; i < 48; i++) {
        int64_t m = -(int64_t)((kv >> (47 - i)) & 1u);

        dst[i] = _mm_set1_epi64x((long long)m);
    }
}

static void build_kmask1(vtype km[16][48], const uint64_t *rk, int decrypt)
{
    int r;

    for (r = 0; r < 16; r++) {
        set_round_masks(km[r], rk[decrypt != 0 ? (15 - r) : r]);
    }
}

static void build_kmask3(vtype km[48][48], const uint64_t *rk1,
                         const uint64_t *rk2, const uint64_t *rk3,
                         int decrypt)
{
    const uint64_t *keys[3];
    int dirs[3];
    int r;

    if (decrypt != 0) {
        keys[0] = rk3;
        keys[1] = rk2;
        keys[2] = rk1;
        dirs[0] = 1;
        dirs[1] = 0;
        dirs[2] = 1;
    } else {
        keys[0] = rk1;
        keys[1] = rk2;
        keys[2] = rk3;
        dirs[0] = 0;
        dirs[1] = 1;
        dirs[2] = 0;
    }
    for (r = 0; r < 48; r++) {
        int seg = r / 16;
        int rr = r % 16;

        set_round_masks(km[r], keys[seg][dirs[seg] != 0 ? (15 - rr) : rr]);
    }
}

/* ------------------------------------------------------------------ */
/* Feistel rounds                                                      */
/* ------------------------------------------------------------------ */

/*
 * Evaluate the eight S-boxes for one round.  `ein` is the first index into
 * the 48-bit E expansion, `sout` the first index into the 32-bit S output.
 * Both are compile-time constants at every call site.
 */
#define DES_SBOX(fn, ein, sout)                                               \
    do {                                                                      \
        vtype a1 = _mm_xor_si128(r[des_e[(ein) + 0] - 1], km[(ein) + 0]);     \
        vtype a2 = _mm_xor_si128(r[des_e[(ein) + 1] - 1], km[(ein) + 1]);     \
        vtype a3 = _mm_xor_si128(r[des_e[(ein) + 2] - 1], km[(ein) + 2]);     \
        vtype a4 = _mm_xor_si128(r[des_e[(ein) + 3] - 1], km[(ein) + 3]);     \
        vtype a5 = _mm_xor_si128(r[des_e[(ein) + 4] - 1], km[(ein) + 4]);     \
        vtype a6 = _mm_xor_si128(r[des_e[(ein) + 5] - 1], km[(ein) + 5]);     \
        fn(a1, a2, a3, a4, a5, a6, &S[(sout) + 0], &S[(sout) + 1],            \
           &S[(sout) + 2], &S[(sout) + 3]);                                   \
    } while (0)

/*
 * Sixteen Feistel rounds on 64 bit planes.  `kmall` is 16 * 48 masks.  The
 * L/R arrays are swapped by pointer, not copied; the array that held L is
 * dead once the new R has been computed, so it becomes the scratch buffer.
 */
static void des_rounds(vtype st[64], const vtype *kmall)
{
    vtype L[32];
    vtype R[32];
    vtype T[32];
    vtype S[32];
    vtype *l = L;
    vtype *r = R;
    vtype *t = T;
    vtype *tmp;
    int i;
    int rr;

    for (i = 0; i < 32; i++) {
        L[i] = st[i];
        R[i] = st[32 + i];
    }
    for (rr = 0; rr < 16; rr++) {
        const vtype *km = kmall + 48 * rr;

        DES_SBOX(bs_s1, 0, 0);
        DES_SBOX(bs_s2, 6, 4);
        DES_SBOX(bs_s3, 12, 8);
        DES_SBOX(bs_s4, 18, 12);
        DES_SBOX(bs_s5, 24, 16);
        DES_SBOX(bs_s6, 30, 20);
        DES_SBOX(bs_s7, 36, 24);
        DES_SBOX(bs_s8, 42, 28);
        for (i = 0; i < 32; i++) {
            t[i] = _mm_xor_si128(l[i], S[des_p[i] - 1]);
        }
        tmp = l;
        l = r;
        r = t;
        t = tmp;
    }
    /* The 16th round leaves the halves unswapped: preoutput = R || L. */
    for (i = 0; i < 32; i++) {
        st[i] = r[i];
        st[32 + i] = l[i];
    }
}

/* Apply IP, `nrounds`/16 DES cores, and FP to the 64 planes. */
static void des_plane_crypt(vtype st[64], const vtype *kmall,
                            unsigned nrounds)
{
    vtype u[64];
    unsigned seg;
    int i;

    for (i = 0; i < 64; i++) {
        u[i] = st[des_ip[i] - 1];
    }
    for (seg = 0; seg < nrounds / 16u; seg++) {
        des_rounds(u, kmall + (size_t)seg * 16u * 48u);
    }
    for (i = 0; i < 64; i++) {
        st[i] = u[des_fp[i] - 1];
    }
}

/* ------------------------------------------------------------------ */
/* Block <-> planes and one 128-block group                            */
/* ------------------------------------------------------------------ */

static void load128(uint64_t a0[64], uint64_t a1[64], const uint8_t *in)
{
    int b;

    for (b = 0; b < 64; b++) {
        a0[b] = aead_load_be64(in + 8u * (size_t)b);
        a1[b] = aead_load_be64(in + 512u + 8u * (size_t)b);
    }
    transpose64(a0);
    transpose64(a1);
}

static void store128(uint8_t *out, const uint64_t a0[64],
                     const uint64_t a1[64])
{
    int b;

    for (b = 0; b < 64; b++) {
        aead_store_be64(out + 8u * (size_t)b, a0[b]);
        aead_store_be64(out + 512u + 8u * (size_t)b, a1[b]);
    }
}

static void des_group128(uint8_t *out, const uint8_t *in,
                         const vtype *kmall, unsigned nrounds)
{
    uint64_t a0[64];
    uint64_t a1[64];
    uint64_t pair[2];
    vtype st[64];
    int i;

    load128(a0, a1, in);
    for (i = 0; i < 64; i++) {
        st[i] = _mm_set_epi64x((long long)a1[i], (long long)a0[i]);
    }
    des_plane_crypt(st, kmall, nrounds);
    for (i = 0; i < 64; i++) {
        _mm_storeu_si128((__m128i *)(void *)pair, st[i]);
        a0[i] = pair[0];
        a1[i] = pair[1];
    }
    transpose64(a0);
    transpose64(a1);
    store128(out, a0, a1);
}

/* ------------------------------------------------------------------ */
/* Public kernels                                                      */
/* ------------------------------------------------------------------ */

size_t aead_des_bitsliced_blocks(uint8_t *out, const uint8_t *in,
                                 size_t nblocks, const uint64_t *rk,
                                 int decrypt)
{
    vtype km[16][48];
    size_t done = 0u;

    if (nblocks < 128u) {
        return 0u;
    }
    build_kmask1(km, rk, decrypt);
    while (nblocks - done >= 128u) {
        des_group128(out + 8u * done, in + 8u * done, &km[0][0], 16u);
        done += 128u;
    }
    return done;
}

size_t aead_des_ede3_bitsliced_blocks(uint8_t *out, const uint8_t *in,
                                      size_t nblocks, const uint64_t *rk1,
                                      const uint64_t *rk2, const uint64_t *rk3,
                                      int decrypt)
{
    vtype km[48][48];
    size_t done = 0u;

    if (nblocks < 128u) {
        return 0u;
    }
    build_kmask3(km, rk1, rk2, rk3, decrypt);
    while (nblocks - done >= 128u) {
        des_group128(out + 8u * done, in + 8u * done, &km[0][0], 48u);
        done += 128u;
    }
    return done;
}
