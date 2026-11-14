#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
LOG=build/sp241-kernel.log
: > "$LOG"

# The library latches a backend per context.  Force each backend explicitly and
# measure: if the gfni kernel is really used, forcing soft must be ~10x slower.
cat > "$OUT/force.c" <<'CPP'
#include <aead/aead.h>
#include <aead/aead_camellia.h>
#include <aead/aead_aria.h>
#include <aead/aead_cpu.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <x86intrin.h>
#define SZ (64u*1024u)
static uint8_t pt[SZ], out[SZ], key16[16];
static uint64_t rd(void){ _mm_lfence(); uint64_t t=__rdtsc(); _mm_lfence(); return t; }
static double bench(void (*fn)(void)){
    double best=1e30;
    for(int r=0;r<9;r++){ uint64_t t0=rd(); fn(); uint64_t t1=rd();
        double c=(double)(t1-t0)/SZ; if(c<best) best=c; }
    return best;
}
static aead_camellia_key g_cam; static aead_aria_key g_aria;
static void f_cam(void){ aead_camellia_encrypt_blocks(&g_cam,pt,out,SZ/16u); }
static void f_aria(void){ aead_aria_encrypt_blocks(&g_aria,pt,out,SZ/16u); }
int main(void){
    for(size_t i=0;i<SZ;i++) pt[i]=(uint8_t)(i*31u+7u);
    for(int i=0;i<16;i++) key16[i]=(uint8_t)(0xA0^i);
    const char *be = getenv("AEAD_FORCE_BACKEND");
    printf("backend=%s best=%s\n", be?be:"(auto)", aead_backend_best_name());
    if(aead_camellia_init(&g_cam,key16,16)!=AEAD_OK) return 1;
    if(aead_aria_init(&g_aria,key16,16)!=AEAD_OK) return 1;
    printf("  Camellia %8.4f cpb\n", bench(f_cam));
    printf("  ARIA     %8.4f cpb\n", bench(f_aria));
    aead_camellia_clear(&g_cam); aead_aria_clear(&g_aria);
    return 0;
}
CPP

gcc -std=c99 -O3 -Iinclude "$OUT/force.c" build/wsl-release-native/libaead.a -lcrypto \
    -o "$OUT/force" > "$OUT/forcecc.log" 2>&1
echo "cc rc=$?" >> "$LOG"
head -3 "$OUT/forcecc.log" >> "$LOG"
if [ -x "$OUT/force" ]; then
  for be in auto gfni avx512 soft; do
    echo "--- AEAD_FORCE_BACKEND=$be ---" >> "$LOG"
    AEAD_FORCE_BACKEND=$be timeout 120 "$OUT/force" >> "$LOG" 2>&1
  done
fi
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

