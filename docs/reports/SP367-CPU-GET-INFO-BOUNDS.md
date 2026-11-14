# SP367 — `aead_cpu_get_info` 字段边界与 `aead_cpu_init` 幂等性审查

## 背景

SP366 同族——审查 `aead_cpu_get_info`（`src/core/aead_cpu.c:991-1071`）的
CPUID 解码与缓冲区边界，以及 `aead_cpu_init`（`:804-849`）的幂等性/线程安全。

## 一、排查结论

- **字段边界**（`sp367_scan1.py`）：
  - `vendor[13]`：3 次 `aead_copy_cstr`（+0/+4/+8，各 4 字节）全部
    `off < 13` 且 `n ≤ cap-off`；
  - `brand[49]`：`memcpy` 3×16=48 字节 + `brand[48]='\0'`（48 ≤ 49）；
  - 各架构固定 vendor 串（ARM 3 / RISC-V 6 / PowerPC 7 / IBM-Z 5 /
    MIPS64 6 / LoongArch 9）全部 ≤ 13；
  - **10 次 copy 调用全部边界 OK**；
- **CPUID 解码**（x86，`:999-1043`）：vendor 由 leaf 0 的 EBX/EDX/ECX
  拼 12 字节；stepping/model/family 由 leaf 1 EAX 解码（含 family 0xF
  扩展、model 0x6/0xF 扩展）；brand 由 leaf 0x80000002-4 拼 48 字节并去前导空格；
- **前置条件**：`out == NULL` → `NULL_PTR`；`memset(out, 0, sizeof)` 保证
  未填充字段为 0；
- **`aead_cpu_init` 幂等性**（`:804-849`）：`READY` → 立即 `OK`；CAS
  `UNINIT→BUSY` 单次检测；`BUSY` → 无锁 yield 等待至 `READY`；
- **测试覆盖**（`tests/soft/test_core_utils.c:712-720`）：
  - `aead_cpu_get_info` 返回 `OK`、`feature_bits` 一致、vendor 非空、
    NULL → `NULL_PTR`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证非 x86 架构的 vendor 串是否与实际硬件一致（需交叉构建）；
- 未验证 `aead_cpu_init` 在真并行下的竞态（需 TSAN/压力测试）。
