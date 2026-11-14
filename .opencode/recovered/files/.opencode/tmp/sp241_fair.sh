#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
mkdir -p "$OUT"
LOG=build/sp241-fair.log
: > "$LOG"

cat > "$OUT/fair.c" <<'CPP'
/* Independent fair A/B/B/A: BOTH sides build their context OUTSIDE the timer.
   Ours: aead_*_init once, then encrypt_blocks per rep.
   OSSL: EVP_CIPHER_fetch + N ctx new/init once, then EncryptUpdate per rep.
   This isolates the data pass on both sides, which is what a throughput
   comparison must do. */
#include <aead/aead.h>
#include <aead/aead_camellia.h>
#include <aead/aead_aria.h>
#include <aead/aead_seed.h>
#include <aead/aead_des.h>
#include <aead/aead_rc2.h>
#include <openssl/evp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86intrin.h>

#define SZ (64u*1024u)
#define REPS 9
static uint8_t pt[SZ], co[SZ], cr[SZ];
static uint8_t key16[16], key24[24];

static uint64_t rd(void){ _mm_lfence(); uint64_t t=__rdtsc(); _mm_lfence(); return t; }

typedef void (*our_fn)(void);

static aead_camellia_key g_cam;
static aead_aria_key g_aria;
static aead_seed_key g_seed;
static aead_des_ede3_key g_des;
static aead_rc2_key g_rc2;
static void o_cam(void){ aead_camellia_encrypt_blocks(&g_cam,pt,co,SZ/16u); }
static void o_aria(void){ aead_aria_encrypt_blocks(&g_aria,pt,co,SZ/16u); }
static void o_seed(void){ aead_seed_encrypt_blocks(&g_seed,pt,co,SZ/16u); }
static void o_des(void){ aead_des_ede3_encrypt_blocks(&g_des,pt,co,SZ/8u); }
static void o_rc2(void){ aead_rc2_encrypt_blocks(&g_rc2,pt,co,SZ/8u); }

static double med(double *a){ double b[REPS]; memcpy(b,a,sizeof b);
  for(int i=0;i<REPS;i++)for(int j=i+1;j<REPS;j++)if(b[j]<b[i]){double t=b[i];b[i]=b[j];b[j]=t;}
  return b[REPS/2]; }

static void cmp(const char *name, our_fn f, const char *ossl, const uint8_t *k,
                int klen, int rc2bits, int init_rc)
{
    EVP_CIPHER_CTX *cs[REPS];
    const EVP_CIPHER *ci = EVP_CIPHER_fetch(NULL, ossl, NULL);
    double o[REPS], c[REPS];
    int r, match = 1;
    if (!ci) { printf("%-22s [OpenSSL %s unavailable]\n", name, ossl); return; }
    for (r=0;r<REPS;r++){ cs[r]=EVP_CIPHER_CTX_new();
        EVP_EncryptInit_ex(cs[r],ci,NULL,NULL,NULL);
        EVP_CIPHER_CTX_set_padding(cs[r],0);
        if(rc2bits>0) EVP_CIPHER_CTX_ctrl(cs[r],EVP_CTRL_SET_RC2_KEY_BITS,rc2bits,NULL);
        EVP_EncryptInit_ex(cs[r],NULL,NULL,k,NULL); }
    memset(cr,0,SZ); f();
    { int l=0; EVP_EncryptUpdate(cs[0],cr,&l,pt,(int)SZ); }
    memset(co,0,SZ); f();
    match = memcmp(co,cr,SZ)==0;
    for (r=0;r<REPS;r++){
        uint64_t t0,t1; int l=0;
        if (r&1){ t0=rd(); EVP_EncryptUpdate(cs[r],cr,&l,pt,(int)SZ); t1=rd();
                  c[r]=(double)(t1-t0)/SZ;
                  t0=rd(); f(); t1=rd(); o[r]=(double)(t1-t0)/SZ; }
        else   { t0=rd(); f(); t1=rd(); o[r]=(double)(t1-t0)/SZ;
                  t0=rd(); EVP_EncryptUpdate(cs[r],cr,&l,pt,(int)SZ); t1=rd();
                  c[r]=(double)(t1-t0)/SZ; }
    }
    printf("%-22s ours %8.4f  openssl %8.4f  ratio %6.2fx  %s  (init rc=%d)\n",
           name, med(o), med(c), med(c)>0?med(o)/med(c):0.0,
           match?"byte-exact":"*** MISMATCH ***", init_rc);
    for(r=0;r<REPS;r++) EVP_CIPHER_CTX_free(cs[r]);
    EVP_CIPHER_free((EVP_CIPHER*)ci);
}

int main(void){
    for (size_t i=0;i<SZ;i++) pt[i]=(uint8_t)(i*31u+7u);
    for (int i=0;i<16;i++) key16[i]=(uint8_t)(0xA0^i);
    for (int i=0;i<24;i++) key24[i]=(uint8_t)(0x5B^i);
    printf("=== fair A/B/B/A, context built OUTSIDE the timer (64 KiB, median of 9) ===\n");
    if (aead_camellia_init(&g_cam,key16,16)==AEAD_OK)
        { cmp("Camellia-128-ECB",o_cam,"CAMELLIA-128-ECB",key16,16,0,0); aead_camellia_clear(&g_cam); }
    if (aead_aria_init(&g_aria,key16,16)==AEAD_OK)
        { cmp("ARIA-128-ECB",o_aria,"ARIA-128-ECB",key16,16,0,0); aead_aria_clear(&g_aria); }
    if (aead_seed_init(&g_seed,key16,16)==AEAD_OK)
        { cmp("SEED-ECB",o_seed,"SEED-ECB",key16,16,0,0); aead_seed_clear(&g_seed); }
    if (aead_des_ede3_init(&g_des,key24,24)==AEAD_OK)
        { cmp("3DES-EDE3-ECB",o_des,"DES-EDE3-ECB",key24,24,0,0); aead_des_ede3_clear(&g_des); }
    if (aead_rc2_init(&g_rc2,key16,16)==AEAD_OK)
        { cmp("RC2-128-ECB",o_rc2,"RC2-ECB",key16,16,128,0); aead_rc2_clear(&g_rc2); }
    return 0;
}
CPP

echo "=== build ===" >> "$LOG"
gcc -std=c99 -O3 -Iinclude "$OUT/fair.c" build/wsl-release-native/libaead.a -lcrypto \
    -o "$OUT/fair" > "$OUT/cc.log" 2>&1
echo "  cc rc=$?" >> "$LOG"
head -5 "$OUT/cc.log" >> "$LOG"
if [ -x "$OUT/fair" ]; then
  timeout 300 "$OUT/fair" > build/sp241-fair-run.log 2>&1
  echo "  run rc=$?" >> "$LOG"
  cat build/sp241-fair-run.log >> "$LOG"
else
  echo "  BUILD FAILED" >> "$LOG"
fi
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

