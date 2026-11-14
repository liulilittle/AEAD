import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP235：跑通余下三个从未执行的门禁——`build-perf-usability.sh` **EXIT=0**、'
        '`test-async-usability.sh` **EXIT=0（async-usability gate PASSED）**、'
        '`cross-arch-identity.sh` 修复后 **RESULT: PASS**（a64/armv7-max/armv7-cortex-a15 全 IDENTICAL）。'
        '**D-486**：后者的 `A32_LIB="build/arm32/libaead.a"` 指向**没有任何脚本会产出**的目录'
        '（`build-wsl.sh` 只支持 native|aarch64），改 `build-deliver-arm32/libaead.a`，'
        '并另建两棵缺失的 `build-wsl.sh` 树。**D-487**：变异测试第一次选 `sha256_soft.c` 是**无效变异**'
        '（x86 走 SHA-NI，该文件是死代码）；改用 `aead_ascon_internal.h` 轮常数 `0xf0→0xf1`'
        '（Ascon 无加速内核）→ 门禁 EXIT=1 三配置全 DIFFERS，还原 EXIT=0 全 IDENTICAL。'
        'build-deliver 124/124。build/SP235-REMAINING-GATES.md，D-486/D-487。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP235 — 跑通余下三个从未执行的门禁；修 cross-arch-identity 的失效 arm32 路径
三个门禁首次执行：`build-perf-usability.sh` **EXIT=0**；`test-async-usability.sh`
**EXIT=0**（`== async-usability gate PASSED ==`，含 ASan+UBSan 构建、全量套件、
OFF 态无 Boost/OpenSSL 引用）；`cross-arch-identity.sh` 修复后 **RESULT: PASS**
（a64 / armv7 qemu max / armv7 qemu cortex-a15 全部 IDENTICAL）。
**D-486**：`cross-arch-identity.sh` 的 `A32_LIB="build/arm32/libaead.a"` 指向
**没有任何脚本会产出**的目录（`build-wsl.sh` 只接受 native|aarch64）；arm32 的
交付树是 `build-deliver-arm32`（toolchain 标志与门禁编译 probe 的标志逐字相同）。
改路径 + 注释；另建 `build/wsl-release-native-shipped` 与 `build/wsl-release-aarch64`
（均 EXIT=0）。
**D-487**：变异测试第一次改 `sha256_soft.c` 的 K[0] → 门禁仍 PASS，看似"没牙齿"；
实为 **x86 走 SHA-NI，该文件是死代码**，变异无效。改用
`src/core/aead_ascon_internal.h` 轮常数 `0xf0→0xf1`（Ascon-Hash 无加速内核、
探针确实哈希它）→ 门禁 **EXIT=1** 三配置全 DIFFERS；还原后 EXIT=0 全 IDENTICAL。
`build-deliver` **124/124**。
报告 `build/SP235-REMAINING-GATES.md`，D-486/D-487。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

