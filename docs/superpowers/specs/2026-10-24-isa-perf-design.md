# ISA 全平台性能极限优化 + TLS 全算法 + AEAD 设计

状态：**草稿，待用户批准**。批准前不进入实现。

## 0. 背景与硬原则

仓库 `F:\AEAD` 是成熟 C 密码库，已有 AEAD/对称/摘要/KDF/公钥/PQC 实现，以及 TLS 套件注册表与记录层。
现有硬件加速后端**仅 x86 与 ARM**；RISC-V/PPC/s390x/MIPS 仅有可移植软实现。

**硬原则（不可违反）**：每个原语在每个可测 ISA 上必须优化到该平台极限，**无优化空间**。

**方法论原则**：不信任何旧记忆；一切从仓库实测事实出发。

## 1. 范围与判据

### 1.1 可测 ISA（以仓库实测能力为准）

| ISA | 加速特性 |
|---|---|
| x86-64 | AES-NI/AVX2/AVX-512/VAES/GFNI/SHA-NI/IFMA |
| i686 | AES-NI/PCLMUL/AVX2/GFNI（无 AVX-512） |
| AArch64 | AES CE/PMULL/SHA CE/SM4 CE/SM3 CE/NEON/SVE2 |
| ARMv7 | AES/PMULL/SHA1/SHA256（无 SM4/SHA-512） |
| RISC-V 64 | clmul/clmulh/clmulr + sm4ks + aes64es/esm/ks2 + vghsh.vv |
| PowerPC64LE | vcipher/vncipher + vpmsumd + vshasigmaw + vpermxor |
| s390x | km/kmc/kmac/kmctr/kimd/klmd/kma（需 -mzvector） |
| MIPS64 MSA | 仅基础向量（无 AES/SHA builtins） |
| LoongArch64 | LSX/LASX 向量 |

### 1.2 原语范围

全部：对称（分组/流/AEAD）、摘要、MAC/KDF、公钥（ECC/RSA/DSA）、PQC（ML-KEM/ML-DSA/SLH-DSA）。

### 1.3 判据

- **正确性**：字节级对 OpenSSL + 官方 KAT（NIST CAVP、RFC、GB/T）。
- **性能**：TSC cycles/byte，8KiB 与 64KiB，同进程交错测量，≥5 次取中位。**主判据**：实测 cpb ≤ 1.1 × 该算法在该 ISA 的理论下限（§2 建模，含固定开销）。**参考基线**：OpenSSL 同口径对比（OpenSSL 缺失时以软实现为基线），记录比值；"beat OpenSSL" 为参考而非硬门（硬门是理论下限）。
- **无优化空间**：实测 cpb ≤ 1.1 × 该算法在该 ISA 的理论下限，且尝试 ≥3 种替代构造均无改善（负控制）。
- **新 ISA 性能**（无真机）：在 qemu 模拟器下与 OpenSSL 基线对比，加速后端必须显著更快（模拟器开销对双方相同，差值反映内核本身）。
- **TLS 质量**：必须完美对标 OpenSSL 的实现质量 —— 完整握手、互操作、常量时间、抗侧信道、全面测试。**零差异：不能有任何不同。** **理由**：不完美对标会被某些检测封锁阻断，故实现必须完美对标。

## 2. 理论下限建模方法

**"无优化空间"必须有可复现的下限。**

1. **指令成本表**：为每个 ISA 建立指令延迟/吞吐表
   - x86：Agner Fog / uops.info
   - AArch64：ARM ARM
   - RISC-V/PPC/s390x/MIPS/LoongArch：ISA spec + 微基准
2. **原语分解**：把每个原语拆成基本操作（轮函数、CLMUL、GFNI、shuffle、load/store、计数器递增），每步查表得 cycles/block，除以 block 字节数 → 理论 cpb 下限。
3. **微基准校准**：对无法查表的操作用微基准实测。

**产出**：`scripts/floor-model.sh` + `ISA × primitive → 理论 cpb` 矩阵。

## 3. 内核优化方法

1. **审计现状**：对每个 (ISA, primitive)，先测当前 cpb，与理论下限比，算出差距。
2. **优化手段**（按收益排序）：
   - 指令级并行（多路交织隐藏延迟）
   - 寄存器分配（减少 spill）
   - 融合内核（AES+GHASH、Poly1305+ChaCha 等）
   - 减少数据依赖链
   - 预取与对齐
   - 消除分支/常量时间
3. **流程**：建模 → 优化 → 测量 → 若仍 >1.1x 则回到建模复查。

## 4. 负控制证明（"无优化空间"的核心）

对每个 (ISA, primitive)，实现 **≥3 种替代构造**（不同分组大小、不同累加方式、不同指令顺序、不同内存布局），证明没有一种比选定方案更快。

- 记录在 `discover.md`：`[构造N][实测cpb][与选定方案差值][结论]`
- 若某构造更快 → 选定方案不是最优 → 重选 → 重跑负控制
- 这是"无优化空间"的可验收证据

## 5. 测试与验收

- **正确性**：每个原语字节级对 OpenSSL + 官方 KAT。
- **性能**：TSC cpb，8KiB/64KiB，交错测量，≥5 次取中位。
- **验收矩阵**：`ISA × primitive` 每行一条记录，含：理论下限、实测 cpb、比值、负控制结论、正确性证据。
- **门禁脚本**：`scripts/perf-floor-gate.sh`（性能达标 + 负控制 + 正确性三合一）。

## 6. 子项目分解与顺序

按方案 A（方法论优先 + 模板化复制）：

1. **SP1 方法论建立**：选 AES-128-GCM 在 x86 打通完整闭环（建模→优化→负控制），形成模板。
2. **SP2 x86 全原语**：按模板覆盖 x86-64 + i686 全部原语。
3. **SP3 ARM 全原语**：AArch64 + ARMv7。
4. **SP4 新 ISA 后端**：RISC-V/PPC/s390x/MIPS/LoongArch。
5. **SP5 TLS 全算法**：补全注册表中未实现的 cipher + 完整握手状态机（含证书验证、扩展协商、PRF 调度）；实现质量必须完美对标 OpenSSL（常量时间、抗侧信道、互操作测试）。
6. **SP6 AEAD 完整性核对**：确认已实现的 AEAD 满足要求。

## 7. 风险

- **下限建模难度**：某些算法（如 AEAD 融合）的理论下限难以精确推导 → 用微基准 + 已知最优实现交叉验证。
- **工作量**：ISA × 原语矩阵极大 → 每个子项目独立 spec→plan→实现。
- **"无优化空间"的绝对性**：无法证明绝对无空间，只能证明在已尝试的 ≥3 种构造中无更优 → 判据明确为"已尝试构造中无更优"。
- **qemu 性能测量**：模拟器上 TSC 口径不可用 → 新 ISA 的性能测量需用真机或周期精确模拟，判据需相应调整。

## 8. 未决问题

- 新 ISA（无真机）的性能测量口径：qemu 无法提供 TSC cpb。需决定：真机要求 or 周期模型 or 仅正确性。
- TLS 握手状态机的范围：是否实现完整握手（含证书验证、扩展协商）还是仅 PRF/密钥派生。
