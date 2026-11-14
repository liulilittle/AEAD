# SP235 — 跑通余下三个从未执行的门禁；修 cross-arch-identity 的失效 arm32 路径

## 一、三个门禁的首次执行结果

| 门禁 | 结果 |
|---|---|
| `build-perf-usability.sh` | **EXIT=0**（构建 `build/aead-perf-usability`，无回退） |
| `test-async-usability.sh` | **EXIT=0**，`== async-usability gate PASSED ==`（3 阶段：ASan+UBSan 构建/全量套件/OFF 态无 Boost-OpenSSL 引用） |
| `cross-arch-identity.sh` | 修复后 **RESULT: PASS**（a64 / armv7-max / armv7-cortex-a15 全部 IDENTICAL） |

## 二、D-486：`cross-arch-identity.sh` 的 arm32 库路径指向**没有任何脚本会产出**的目录

现象：首次运行直接 `MISSING LIBRARY: build/arm32/libaead.a`。

根因：门禁硬编码三个库路径，其中两个与 `build-wsl.sh` 的命名一致
（`build/wsl-release-native-shipped`、`build/wsl-release-aarch64`），但第三个
`build/arm32` **不是任何构建脚本的产物**——`build-wsl.sh` 只支持
`native|aarch64`（`scripts/build-wsl.sh:48,63`），arm32 的交付树是
`build-deliver-arm32`（用 `cmake/toolchain-arm32-linux-gnueabihf.cmake` 配置）。

修法：`A32_LIB` 改为 `build-deliver-arm32/libaead.a`，并加注释说明
`build-wsl.sh` 不支持 arm32、该树的 toolchain 标志（`-march=armv7-a -mfpu=neon
-mfloat-abi=hard`）与门禁编译 probe 的标志完全一致。

另需先构建两棵缺失的树：`./scripts/build-wsl.sh release native --no-tests`（EXIT=0）
与 `./scripts/build-wsl.sh release aarch64`（EXIT=0）。

## 三、变异测试（第16条）

### 3.1 第一次尝试是**无效变异**（记入教训）

变异 `src/soft/sha256_soft.c` 的 K[0]（`0x428a2f98u`→`0x428a2f99u`）并只重建 x86
shipped 树 → 门禁仍报 **IDENTICAL / PASS**。

原因：x86 上 SHA-256 走 **SHA-NI**（`sha256_shani.c`），`sha256_soft.c` 是**死代码**。
变异没有改变任何实际输出，"IDENTICAL" 是正确结论——**不是门禁没牙齿，而是变异选错了目标**。
这与 D-485 是同一类错误：变异必须落在**被执行**的路径上。

### 3.2 有效变异：Ascon 轮常数

`Ascon-Hash256` 在 `src/soft/digest_api.c` 里**没有任何加速内核**（`src/x86/` 下
无 ascon 文件），探针又确实哈希了 `AEAD_DIGEST_ASCON_HASH256`，所以它的输出在所有
架构上都来自同一段软实现。

变异 `src/core/aead_ascon_internal.h` 的轮常数 `0xf0ull`→`0xf1ull`，只重建 x86 shipped：

| 阶段 | 结果 |
|---|---|
| 施变异 | **EXIT=1**，`a64 / a32max / a32a15` 全部 **DIFFERS**，`RESULT: FAIL (3 problem(s))` |
| 还原 | **EXIT=0**，全部 **IDENTICAL**，`RESULT: PASS` |

## 四、副作用复核

- `src/core/aead_ascon_internal.h` 已逐字节还原（`grep` 确认 `0xf0ull` 在位、`0xf1ull` 计数 0）。
- `build-deliver` **124/124**。
- 两棵新建树 `build/wsl-release-native-shipped`、`build/wsl-release-aarch64`
  是 `build-all.sh` 的标准阶段产物，保留它们不会引入新面。

## 未验证

- `cross-arch-identity.sh` 的 MSVC 第 4 步（`build/msvc-x64/aead.lib` 未构建，门禁明确跳过）。
- 新建的 aarch64 shipped 树未跑 qemu 套件（本轮只用它做字节一致性比较）。
- `build-perf-usability.sh` 只验证了构建，未做性能断言（它的产出是 harness，不是门禁）。
