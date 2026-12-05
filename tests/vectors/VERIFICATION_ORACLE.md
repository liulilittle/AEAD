# 交付验证记录 / Delivery verification transcript

本文件记录 `tests/oracle/` 与 `tests/vectors/` 全部交付物的**真实执行输出**。
所有命令都在 WSL Ubuntu-24.04（`/mnt/f/AEAD`）内执行，输出为原样粘贴，未手工改写。
This file records the **real output** of every verification step for
`tests/oracle/` and `tests/vectors/`. All commands ran in WSL Ubuntu-24.04 under
`/mnt/f/AEAD`; the output is pasted verbatim.

环境 / Environment:

```
OpenSSL 3.0.13 30 Jan 2024 (Library: OpenSSL 3.0.13 30 Jan 2024)
gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
Python 3.12.3, cryptography 50.0.2, pycryptodome 4.1.0, pypdf 6.21.1
valgrind 3.22.0
```

---

## 1. 编译 / Build (with -Werror)

```console
$ wsl -d Ubuntu-24.04 -- bash -c "cd /mnt/f/AEAD/tests/oracle && \
    gcc -std=c99 -O2 -Wall -Wextra -Werror -o ossl_oracle ossl_oracle.c -lcrypto"
$ echo $?
0
```

```console
$ wsl -d Ubuntu-24.04 -- bash -c "cd /mnt/f/AEAD/tests/oracle && \
    gcc -std=c99 -O2 -Wall -Wextra -Werror -o probe-openssl probe-openssl.c -lcrypto && \
    gcc -std=c99 -O2 -Wall -Wextra -Werror -I../vectors -o verify_kats verify_kats.c -lcrypto"
$ echo $?
0
```

三个程序在 `-Wall -Wextra -Werror` 下零告警。
All three compile warning-free under `-Wall -Wextra -Werror`.

---

## 2. 能力探测 / Capability probe

```console
$ cd tests/oracle && ./probe-openssl > probe-output.txt
$ grep -E 'AES-128-OCB|AES-128-SIV|AES-128-GCM-SIV|SM4-GCM|SM4-CCM|SM4-XTS|POLY1305|GMAC|CMAC|HKDF' probe-output.txt | head -12
AES-128-OCB          YES
AES-128-SIV          YES
AES-128-GCM-SIV      no
SM4-GCM              no
SM4-CCM              no
SM4-XTS              no
POLY1305             YES
GMAC                 YES
CMAC                 YES
HKDF                 YES
```

完整结论见 `PROBE_OPENSSL.md`，原始输出见 `probe-output.txt`。

---

## 3. 预言机自检（每算法 200 条随机用例）/ Oracle self-check

```console
$ bash scripts/oracle-selfcheck.sh 200
aes-128-ecb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-ecb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-ecb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-cbc          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-cbc          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-cbc          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-cfb128       PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-cfb128       PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-cfb128       PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-ofb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-ofb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-ofb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-ctr          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-ctr          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-ctr          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-xts          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-xts          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-gcm          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-gcm          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-gcm          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-ccm          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-ccm          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-ccm          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-ocb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-ocb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-ocb          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-siv          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-192-siv          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-siv          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-cmac         PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-cmac         PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-128-gmac         PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
aes-256-gmac         PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sm4-ecb              PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sm4-cbc              PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sm4-cfb128           PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sm4-ofb              PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sm4-ctr              PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sm4-gcm              UNSUPPORTED  total=200   ok=0     unsupported=200   other_err=0    selfcheck=0
sm4-ccm              UNSUPPORTED  total=200   ok=0     unsupported=200   other_err=0    selfcheck=0
chacha20             PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
chacha20-poly1305    PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
poly1305             PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
ghash                PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
sha256               PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
hkdf-sha256          PASS         total=200   ok=200   unsupported=0     other_err=0    selfcheck=0
FAIL=0
```

44 个算子全部 PASS（每个 200 条随机用例，回环自检零失败），2 个 UNSUPPORTED
（`sm4-gcm` / `sm4-ccm`，本机 OpenSSL 不提供，属预期）。
44 operators PASS (200 random cases each, zero self-check failures); 2 are
UNSUPPORTED because this OpenSSL build lacks them.

---

## 4. KAT 校验 / KAT verification

```console
$ cd tests/oracle && ./verify_kats
SKIPROW OCB tag length != 16 (OpenSSL 3.0 fixes it at 16) [RFC 7253 Appendix A, tag length 96 bits]
SKIPROW SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13 [RFC 8998 A.1 (verified with `cryptography` SM4-GCM)]
SKIPROW SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13 [RFC 8998 A.2 (verified by reconstructing CCM on the OpenSSL SM4 block cipher)]
SKIPROW XChaCha20 not provided by OpenSSL 3.0.13 [draft-irtf-cfrg-xchacha-03 A.3.1 (AEAD_XCHACHA20_POLY1305)]
SKIPROW XChaCha20 not provided by OpenSSL 3.0.13 [draft-irtf-cfrg-xchacha-03 A.3.2.1 (XChaCha20 keystream, counter 0)]
OK 513
ROWS 417 checked, 5 skipped, 422 total
SKIP 5 assertions (primitives this OpenSSL build does not provide: OCB 96-bit tag, SM4-GCM, SM4-CCM, XChaCha20)
$ echo $?
0
```

### 对账 / Accounting

| 项 | 数值 |
|---|---:|
| `kat_*.h` 中的向量条数（14 个文件） | **422** |
| `verify_kats` 实际遍历的行 | **422** |
| 其中逐条校验通过 | **417** |
| 其中因本机 OpenSSL 缺原语而跳过（逐条列于 `SKIPROW`） | **5** |
| 断言数（一行向量可能产生 ct+tag 两个断言） | **513** |

跳过的 5 条与原因（输出已逐条打印）：

| # | 向量 | 原因 | 替代校验 |
|---:|---|---|---|
| 1 | RFC 7253 OCB 96 位 tag | OpenSSL 3.0 的 OCB tag 固定 16 字节 | pycryptodome（生成时）+ `gen-kats.py` |
| 2 | RFC 8998 A.1 SM4-GCM | OpenSSL 3.0.13 无 SM4-GCM | `cryptography` SM4-GCM（生成时） |
| 3 | RFC 8998 A.2 SM4-CCM | OpenSSL 3.0.13 无 SM4-CCM | 在 OpenSSL SM4 分组密码上重建 CCM（生成时） |
| 4 | xchacha A.3.1 AEAD_XCHACHA20_POLY1305 | OpenSSL 无 XChaCha20 | pycryptodome（生成时） |
| 5 | xchacha A.3.2.1 XChaCha20 keystream | 同上 | pycryptodome（生成时） |

**422 = 417 校验 + 5 跳过**，与文件条数完全对上。
**422 = 417 verified + 5 skipped**, matching the header row counts exactly.

`kat_eax.h`（9 条）与 `kat_gcmsiv.h`（44 条）虽然 OpenSSL 不提供，但**不是跳过**：
`verify_kats.c` 内置了独立参考实现（EAX 用 CMAC 构造；GCM-SIV 用自写 POLYVAL +
32 位小端计数器 CTR），因此这 53 条是真正被逐条校验的。
`kat_eax.h` (9) and `kat_gcmsiv.h` (44) are **not** skipped: `verify_kats.c`
carries independent reference implementations for them, so all 53 are really
verified.

---

## 5. 覆盖门禁 / Coverage gate

```console
$ cd tests/oracle && ./check_kat_coverage.sh
ok   kat_aes.h -> KAT_AES_COUNT
ok   kat_aes_xts.h -> KAT_XTS_COUNT
ok   kat_ccm.h -> KAT_CCM_COUNT
ok   kat_chacha.h -> KAT_CHACHA_COUNT
ok   kat_eax.h -> KAT_EAX_COUNT
ok   kat_gcm.h -> KAT_GCM_COUNT
ok   kat_gcmsiv.h -> KAT_GCMSIV_COUNT
ok   kat_hkdf.h -> KAT_HKDF_COUNT
ok   kat_ocb.h -> KAT_OCB_COUNT
ok   kat_poly1305.h -> KAT_POLY1305_COUNT
ok   kat_sha256.h -> KAT_SHA256_COUNT
ok   kat_siv.h -> KAT_SIV_COUNT
ok   kat_sm4.h -> KAT_SM4_COUNT
headers iterated: 13
COVERAGE OK
$ echo $?
0
```

### 红证 / Red tests (the gate must fail when a loop is removed)

**红证 1**：把 `KAT_GCMSIV_COUNT` 的循环条件改成永不成立（模拟"头文件被 include
但从不遍历"）：

```console
$ python3 - <<'EOF'
p='verify_kats.c'; s=open(p).read()
s=s.replace('    for (i = 0; i < KAT_GCMSIV_COUNT; i++) {',
            '    for (i = 0; 0 && i < KAT_GCMSIV_COUNT; i++) {', 1)
open(p,'w').write(s)
EOF
$ ./check_kat_coverage.sh
...
FAIL: kat_gcmsiv.h is included but KAT_GCMSIV_COUNT is never iterated in verify_kats.c
...
headers iterated: 12
COVERAGE FAIL
$ echo $?
1
```

**红证 2**：删掉 `#include "kat_eax.h"`：

```console
$ python3 - <<'EOF'
p='verify_kats.c'; s=open(p).read()
s=s.replace('#include "kat_eax.h"\n','',1); open(p,'w').write(s)
EOF
$ ./check_kat_coverage.sh
FAIL: kat_eax.h exists but is not #included by verify_kats.c
COVERAGE FAIL
$ echo $?
1
```

两次红证后都恢复了源文件，重新编译并复跑得到 `OK 513` / `COVERAGE OK`。
Both red tests were followed by restoring the source, rebuilding and re-running
to `OK 513` / `COVERAGE OK`.

### 红证 3–5：`verify_kats` 自身的逐行守卫 / per-row self-guard

`check_kat_coverage.sh` 是**静态**门禁（检查 `#include` 与 `for` 是否配对）。
它查不出"循环在、条件在、但循环体被掏空"这种形态。因此 `verify_kats.c` 里
另有一道**运行时**守卫：

```c
static void row_begin(void) { g_rows++; g_row_mark = g_checked + g_skipped + g_failed; }
static void row_end(const char *id)
{
    if (g_checked + g_skipped + g_failed == g_row_mark) {
        printf("FAIL row verified nothing (no assertion, skip or failure): %s\n", id);
        g_failed++;
    }
}
```

每个 `for (i = 0; i < KAT_*_COUNT; i++)` 都用 `row_begin()` / `row_end(v->id)`
夹住，并在收尾时断言 `g_rows == Σ KAT_*_COUNT`。

**红证 3**（截断循环，`i < 1`）：

```console
$ ./verify_kats
FAIL row accounting: visited 414 rows but headers declare 422 (a loop is missing or truncated)
FAILED 1 of 254 checks (5 skipped)
$ echo $?
1
```

**红证 4**（循环体被掏空，`if (0) check_gcmsiv(...)`）：

```console
$ ./verify_kats
FAIL row verified nothing (no assertion, skip or failure): C.1.  AEAD_AES_128_GCM_SIV, plaintext 0 bytes
FAIL row verified nothing (no assertion, skip or failure): C.1.  AEAD_AES_128_GCM_SIV, plaintext 8 bytes
...
$ echo $?
1
```

**红证 5**（整个 EAX 循环删除）：

```console
$ gcc ... verify_kats.c
verify_kats.c:922:13: error: 'check_eax' defined but not used [-Werror=unused-function]
```

这条被编译器提前拦下——`-Werror` 让"删掉唯一调用点"无法静默通过。

三次红证后均恢复源文件，重编重跑得到 `OK 513` / `422 total`。

**这条守卫是怎么发现的**：红证 4 第一次尝试时程序打印 `OK 182` 且退出码为 0，
说明最初写的守卫只比较了断言总数、没有逐行核对。改成 `row_begin()/row_end()`
后才真正变红。**守卫本身也做过红证，这是它能被信任的唯一理由。**
The guard was found to be inert on its first attempt (`OK 182`, exit 0), which is
why it was rewritten around per-row bracketing and then re-red-tested.

---

## 6. GCM-SIV 的 Python 旁证 / Independent Python cross-check

```console
$ python3 tests/oracle/verify_gcmsiv.py
AES-GCM-SIV: 44 ok, 0 bad
$ echo $?
0
```

---

## 7. Valgrind

```console
$ cd tests/oracle
$ valgrind --error-exitcode=9 --leak-check=summary ./ossl_oracle --repeat 20 --seed 5 --algo aes-128-gcm 2>&1 | tail -4
==3563148==     in use at exit: 0 bytes in 0 blocks
==3563148==   total heap usage: 7,034 allocs, 7,034 frees, 668,634 bytes allocated
==3563148== All heap blocks were freed -- no leaks are possible
==3563148== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
$ echo $?
0
```

```console
$ valgrind --error-exitcode=9 --leak-check=summary ./ossl_oracle --repeat 8 --seed 5 --algo aes-128-siv 2>&1 | tail -2
==3563161== All heap blocks were freed -- no leaks are possible
==3563161== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

$ valgrind --error-exitcode=9 --leak-check=summary ./ossl_oracle --repeat 8 --seed 5 --algo aes-128-ccm 2>&1 | tail -2
==3563163== All heap blocks were freed -- no leaks are possible
==3563163== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

$ valgrind --error-exitcode=9 --leak-check=summary ./ossl_oracle --repeat 8 --seed 5 --algo ghash 2>&1 | tail -2
==3563166== All heap blocks were freed -- no leaks are possible
==3563166== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

$ valgrind --error-exitcode=9 --leak-check=summary ./verify_kats 2>&1 | tail -4
==3563196==     in use at exit: 0 bytes in 0 blocks
==3563196==   total heap usage: 9,661 allocs, 9,661 frees, 1,019,805 bytes allocated
==3563196== All heap blocks were freed -- no leaks are possible
==3563196== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```

`ossl_oracle`（含 SIV / CCM / GHASH 这三条最复杂的路径）与 `verify_kats`
均零错误、零泄漏。
`ossl_oracle` (including the three most intricate paths: SIV, CCM, GHASH) and
`verify_kats` are both error-free and leak-free.

---

## 8. 基线生成与幂等 / Baseline generation and idempotence

```console
$ bash scripts/gen-vectors.sh --count 2000
...
algorithms: 46, cases: 92000, seed: 12345

$ bash scripts/gen-vectors.sh --count 2000 --check
idempotent aes-128-ecb          2000 cases
...
idempotent hkdf-sha256          2000 cases
---
algorithms: 46, cases: 92000, seed: 12345
idempotence check PASSED

$ du -sh tests/vectors/generated && ls tests/vectors/generated | wc -l
299M    tests/vectors/generated
46
```

46 个算法 × 2000 条 = 92000 条基线，固定 seed 下字节完全一致。
46 algorithms x 2000 cases = 92000 baseline entries, byte-identical for a
fixed seed.

---

## 9. 差分脚本 / Differential script

自比对（oracle 对 oracle，应当 100% 通过）：

```console
$ bash scripts/oracle-diff.sh --candidate tests/oracle/ossl_oracle \
      --algo aes-128-gcm --count 100 --seed 3
---
pass=100 fail=0 unsupported=0 total=100  pass-rate=100.00%
DIFF OK

$ bash scripts/oracle-diff.sh --candidate tests/oracle/ossl_oracle \
      --count 50 --seed 3
---
pass=2300 fail=0 unsupported=0 total=2300  pass-rate=100.00%
DIFF OK
```

红证（故意错误的候选，永远回 `OK 00`）：

```console
$ cat /tmp/bad_candidate.py
import sys
for line in sys.stdin:
    if line.strip():
        sys.stdout.write("OK 00\n"); sys.stdout.flush()

$ bash scripts/oracle-diff.sh --candidate /tmp/bad_candidate.py \
      --algo aes-128-ecb --count 5 --seed 1 --stop-on-first
MISMATCH [aes-128-ecb]
  request : aes-128-ecb key=1d1d579d00d9818d3895de9c10ff6131 in=b2a8c197...
  oracle  : OK 4398edbb66cd754ba07d86d42a8f2037d40153c77f73d7ae1dd155d...
  candidate: OK 00
stopping at first mismatch (--stop-on-first)
```

脚本正确报告首个不一致的完整上下文（算法、key、iv、aad、pt 与两侧输出）。
The script reports the first mismatch with full context.

---

## 10. KAT 头文件体积 / KAT header sizes

```console
$ wsl -d Ubuntu-24.04 -- bash -c 'cd /mnt/f/AEAD/tests/vectors && ls -l kat_*.h'
-rwxrwxrwx 1 jay jay  8099 kat_aes.h
-rwxrwxrwx 1 jay jay  8587 kat_aes_xts.h
-rwxrwxrwx 1 jay jay  2993 kat_ccm.h
-rwxrwxrwx 1 jay jay 13099 kat_chacha.h
-rwxrwxrwx 1 jay jay  3512 kat_eax.h
-rwxrwxrwx 1 jay jay  8591 kat_gcm.h
-rwxrwxrwx 1 jay jay 14452 kat_gcmsiv.h
-rwxrwxrwx 1 jay jay  2413 kat_hkdf.h
-rwxrwxrwx 1 jay jay  5955 kat_ocb.h
-rwxrwxrwx 1 jay jay  4323 kat_poly1305.h
-rwxrwxrwx 1 jay jay  3652 kat_sha256.h
-rwxrwxrwx 1 jay jay  2059 kat_siv.h
-rwxrwxrwx 1 jay jay  2602 kat_sm4.h
```

没有头文件超过 15 KB。两个原本会膨胀的向量改为**重复规格**：

* `kat_sha256.h`：1,000,000 个 `'a'` 的输入存为
  `extra = "SHA-256 repeat=61:1000000"`，而不是 2 MB 的内联十六进制
  （曾一度达到 2,003,603 字节，现为 3,652 字节）。
* `kat_ccm.h`：SP 800-38C 示例 4 的 65536 字节 AAD 是 256 字节模式的
  256 次重复，存为 `extra = "CCM aad-repeat=256"` 加模式本身，而不是 128 KB
  的内联十六进制（曾达到 133,517 字节，现为 2,993 字节）。

两者的展开逻辑都在 `verify_kats.c` 里（`check_sha256_repeat()` 与
`check_ccm_repeated_aad()`），并且**展开后仍逐条与文档值比对**——不是跳过校验。
No header exceeds 15 KB. The two vectors that would have ballooned store a
repetition spec instead of inline hex, and `verify_kats.c` expands them and
still compares against the document value.

---

## 11. 最终状态 / Final state

```console
$ cd tests/oracle
$ ./verify_kats
$ ./check_kat_coverage.sh
$ python3 verify_gcmsiv.py
SKIPROW OCB tag length != 16 (OpenSSL 3.0 fixes it at 16) [RFC 7253 Appendix A, tag length 96 bits]
SKIPROW SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13 [RFC 8998 A.1 (verified with `cryptography` SM4-GCM)]
SKIPROW SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13 [RFC 8998 A.2 (verified by reconstructing CCM on the OpenSSL SM4 block cipher)]
SKIPROW XChaCha20 not provided by OpenSSL 3.0.13 [draft-irtf-cfrg-xchacha-03 A.3.1 (AEAD_XCHACHA20_POLY1305)]
SKIPROW XChaCha20 not provided by OpenSSL 3.0.13 [draft-irtf-cfrg-xchacha-03 A.3.2.1 (XChaCha20 keystream, counter 0)]
OK 513
ROWS 417 checked, 5 skipped, 422 total
SKIP 5 assertions (primitives this OpenSSL build does not provide: OCB 96-bit tag, SM4-GCM, SM4-CCM, XChaCha20)
...
headers iterated: 13
COVERAGE OK
AES-GCM-SIV: 44 ok, 0 bad
```
