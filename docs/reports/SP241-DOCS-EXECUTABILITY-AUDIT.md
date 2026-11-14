# SP241 — `docs/` 可执行性审计：MSVC 环境失配 + §9 性能表整体失真

## 目标

SP240 收尾时把"审计 `docs/` 声称的构建/验证步骤是否都可执行"列为候选。
本轮执行该审计，覆盖 `docs/build/VERIFICATION_BUILD.md`、`docs/build.md`、
`docs/perf-floor-gate.md`、`docs/performance.md`。

## 一、环境声明：MSVC 版本与路径均已失配（已修）

`docs/build/VERIFICATION_BUILD.md` §0 声称：

| 声明 | 实测 |
|---|---|
| MSVC **19.51.36257** | `cl.exe` 报告 **19.44.35229**（toolset 14.44.35207） |
| `…\Visual Studio\18\BuildTools\…\vcvars64.bat` | 该路径**不存在** |
| — | 实际 `…\Visual Studio\2022\Enterprise\…\vcvars64.bat` |

其余环境声明（`uname`、gcc 13.3.0、clang 18.1.3、cmake 3.28.3、qemu 8.2.2、
aarch64-gcc 13.3.0）与主机 CPU 8 项特性**全部 MATCH**。

修法：不硬编码路径，改为描述 `build-msvc.ps1` 的真实行为（先 `vswhere`，
再按 Enterprise/Professional/Community/BuildTools 顺序回退）。

## 二、文档命令与标志：全部有效

`VERIFICATION_BUILD.md` 的 8 条 `wsl -e bash -lc '…'` 调用引用的 6 个脚本
全部存在，文档使用的标志全部为脚本接受的形式：

- `build-wsl.sh release native|aarch64 --clean` ✓
- `qemu-matrix.sh --only smoke --log …` ✓
- `qemu-verify-backend.sh`（默认 FAIL，文档已注明）✓
- `qemu-smoke.sh --log …` ✓
- `build-all.sh` ✓
- `build-msvc.ps1 -Clean -RunTests` / `build-msvc.bat release test` ✓

`docs/perf-floor-gate.md` 的 8 个 `PERF_FLOOR_*` 常量与 `perf-floor-gate.sh`
的 `floor_for()` **逐值一致**（0 差异），且 `ALL_PRIMITIVES` 覆盖全部 8 项。

`docs/build.md` 引用的 `check-cxx-matrix.sh` / `check-cxx-overhead.sh` /
`check-doc-snippets.sh --run` 均存在且接受所示标志。

日志索引 25 条：18 条实体文件**全部存在**；7 条为通配符，其生产者脚本
（`qemu-verify-backend.sh` 默认 `--log-dir build/qemu-backend-verify`、
`verify-scanner-capability.sh`）经实跑确认会产出对应文件。

## 三、§9 性能表整体失真（重大发现，已重写）

`docs/performance.md` §9 声称 Phase 10 遗留/区域算法比 OpenSSL **慢 1.6–15.8x**。
**实测结论相反**：在分发器实际选择的后端（`gfni`）下，本库**更快**。

### 3.1 公平性对比（自写独立探针，上下文均在计时区外构建）

| 算法 | 本库(auto) | OpenSSL 3.0.13 | 比值 | 字节一致 |
|---|---|---|---|---|
| 3DES-EDE3-ECB | 4.92–4.96 | 58.3–60.1 | **0.08x（快 12x）** | ✓ |
| Camellia-128-ECB | 0.83–0.85 | 8.35–8.49 | **0.10x（快 10x）** | ✓ |
| ARIA-128-ECB | 0.50–0.51 | 10.34–10.37 | **0.05x（快 20x）** | ✓ |
| SM3 | 4.60–4.70 | 4.62–5.48 | 0.87–1.00x | ✓ |
| SEED / RC2 | 1.96–2.48 | **不可用** | 不可比 | OpenSSL 3.0.13 无此 provider |

8 KiB 与 64 KiB 结果一致。`EVP_CIPHER_fetch` 与 `EVP_get_cipherbyname`
选择的实现相同（7.93 / 9.76 / 54.92 cpb），排除 provider 选择偏差。

### 3.2 旧数字的出处：**可移植回退路径**

`AEAD_FORCE_BACKEND=soft` 实测 Camellia **19.9–21.2** / ARIA **68.4–68.6** /
3DES **138–143** / SM3 **11.4** cpb，与旧表的 **43.2–49.0 / 67.2–78.2 /
1096–1349 / 16.8–19.4** 同量级、同排序（绝对值不同源于旧会话机器状态，
文档自身已有此告警）。而 `auto`  latches `gfni`：Camellia 1.01 / ARIA 0.61 cpb。

### 3.3 根因：基准不命名它测量的后端

`bench_phase10.c` 与 `bench_ratio.sh` **都不设置** `AEAD_FORCE_BACKEND`
（各 0 处引用），且都调用公开 `*_encrypt_blocks` 入口。因此结果**静默跟随**
库当时选择的后端——旧库这些算法只有软实现，现在有 GFNI/比特切片内核。
用 2026-10-23 的 `libaead.a` 重跑同一探针，复现旧表（Camellia 39.5、
ARIA 85.9、3DES 730.5 cpb ⇒ 3.55x / 5.73x / 12.27x slower），证实旧表
测量的是被取代的库。

此外旧 `bench_phase10.c` 的 `ossl_ecb()` 在**计时区内**新建 OpenSSL 上下文
（`EVP_CIPHER_CTX_new`+init+update+final+free），而本库侧复用预建密钥调度——
这是基准缺陷，旧表同时受"后端漂移"与"两侧操作不对称"两重污染。

### 3.4 文档已重写

- §9 顶部新增结论段与新表（auto/gfni 口径）；
- 旧表保留并标注"Superseded 2026-10-22（保留为回退路径测量）"；
- §9.1 改为"旧表为何说 slower"，并列出各原语当前分发到的内核
  （Camellia/ARIA/SEED→`gfni`、3DES→`des_bitsliced_avx2`、SM3/IDEA/Ascon→软核）；
- §9.2 的 R12 结论改为"对 OpenSSL 实现的每个 Phase 10 原语均已达标"；
- §9.3 补 `AEAD_RATIO_LIB` 与两种后端的复现命令。

## 四、顺带修复：`bench_ratio.sh` 死引用

`docs/performance.md` §9.3 的复现命令链接
`.opencode/tmp/b-full/libaead.a`——**该文件从未被任何脚本创建**，
命令在链接期即失败。改为 `build/wsl-release-native/libaead.a`（可用
`AEAD_RATIO_LIB` 覆盖），并补 fail-closed 守卫。

## 五、变异测试

| 变异 | 结果 |
|---|---|
| `AEAD_FORCE_BACKEND=soft`（复现旧口径） | **行为改变**：Camellia 1.13 → 19.37 cpb，比值 0.10x → 2.33x |
| 删除 `rm -f "$OUT/p"` 陈旧二进制清理 + 指向目录 | **KILLED**：rc=1，陈旧二进制未被执行 |
| 删除缺库守卫 | **KILLED**：rc=1，`BUILD_FAIL` 打印 |
| 还原后 sha256 与变异前 | **逐字节一致** |

## 未验证

- `docs/api/*.zh.md` 与 `*.en.md` 的中英一致性未逐句核对（仅核对命令块）。
- `docs/superpowers/` 下的历史 spec/plan 未审计（属历史档案，非现行声明）。
- `bench_phase10.c` 的 `measure()` 是否另有缺陷（如未做预热）未逐项核验；
  已确认其 OpenSSL 上下文构建位置有误，且它不是文档 §9.3 指定的复现路径。
