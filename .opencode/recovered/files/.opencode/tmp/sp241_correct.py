import io, os

ROOT = '/mnt/f/AEAD'

# ---- correct the SP241 report ----
p = os.path.join(ROOT, 'build', 'SP241-DOCS-EXECUTABILITY-AUDIT.md')
s = io.open(p, encoding='utf-8', newline='').read()

old1 = """## 一、环境声明：MSVC 版本与路径均已失配（已修）

`docs/build/VERIFICATION_BUILD.md` §0 声称：

| 声明 | 实测 |
|---|---|
| MSVC **19.51.36257** | `cl.exe` 报告 **19.44.35229**（toolset 14.44.35207） |
| `…\\Visual Studio\\18\\BuildTools\\…\\vcvars64.bat` | 该路径**不存在** |
| — | 实际 `…\\Visual Studio\\2022\\Enterprise\\…\\vcvars64.bat` |

其余环境声明（`uname`、gcc 13.3.0、clang 18.1.3、cmake 3.28.3、qemu 8.2.2、
aarch64-gcc 13.3.0）与主机 CPU 8 项特性**全部 MATCH**。

修法：不硬编码路径，改为描述 `build-msvc.ps1` 的真实行为（先 `vswhere`，
再按 Enterprise/Professional/Community/BuildTools 顺序回退）。"""

new1 = """## 一、环境声明：**全部正确**（本节是一次已纠正的误报）

`docs/build/VERIFICATION_BUILD.md` §0 的每条声明都经实测核对：

| 声明 | 实测 | 结论 |
|---|---|---|
| MSVC 19.51.36257 @ `…\\18\\BuildTools\\…\\vcvars64.bat` | `vswhere -latest` → `18\\BuildTools`；其 cl.exe 报告 **19.51.36257** | MATCH |
| uname / gcc 13.3.0 / clang 18.1.3 / cmake 3.28.3 / qemu 8.2.2 / aarch64-gcc 13.3.0 | 逐条比对 | 全部 MATCH |
| 主机 CPU 8 项特性 | 逐项核对 /proc/cpuinfo | 全部 present |

**误报经过（记录以免重犯）**：我最初用 `command -v cl.exe` 取版本，得到
19.44.35229（2022\\Enterprise 工具集），据此判定文档失配并改了文档。实际
`build-msvc.ps1` 通过 `vswhere -latest` 选中的是 `18\\BuildTools`，其 cl.exe
正是 **19.51.36257**，且该 vcvars 路径**存在**。文档原本正确，改动已全部回退。

判据教训：**核对文档声明的工具链时，必须用文档/脚本自己用来选择工具链的
那一条路径**（此处为 `vswhere -latest`），而不是 `PATH` 上恰好存在的那个
`cl.exe`——本机同时装了多套 MSVC。"""

if old1 in s:
    s = s.replace(old1, new1, 1)
    print('report section 1 corrected')
else:
    print('REPORT SECTION 1 NOT FOUND')

# ---- correct D-496 in discover.md ----
p2 = os.path.join(ROOT, '.opencode', 'discover.md')
s2 = io.open(p2, encoding='utf-8', newline='').read()

old2 = """## D-496 文档里的环境声明会静默失配，且路径存在性不等于可用
[症状] `docs/build/VERIFICATION_BUILD.md` §0 声称 MSVC 19.51.36257，位于
     `…\\Visual Studio\\18\\BuildTools\\…\\vcvars64.bat`；实测 cl.exe 为
     **19.44.35229**（toolset 14.44.35207），且该路径**不存在**。
[根因] 环境声明是一次性抄录的快照，没有任何机制在工具链变化后更新它；
     而"路径存在"也不是可用性的判据——真实路径随安装版本/版本通道而变。
[判据] ① 文档中凡声称具体版本/绝对路径的，必须由脚本**发现**而非硬编码
     （`build-msvc.ps1` 先 `vswhere` 再按 Enterprise/Professional/Community/
     BuildTools 回退就是正确写法）；② 审计文档环境块时逐条与
     `uname`/`--version`/`command -v` 实测比对，`MATCH`/`DIFFERS` 列表化；
     ③ 版本号与路径要分开核对：版本对而路径错（或反之）都是缺陷。
[实测] 6 项环境声明与 8 项 CPU 特性全部 MATCH；MSVC 版本与路径均 DIFFERS。
[同族] D-482（默认路径指向文档目录）、D-486（引用不存在的产物目录）。"""

new2 = """## D-496 【误报，已撤回】核对工具链时必须用文档自己选择工具链的那条路径
[症状] 我最初用 `command -v cl.exe` 取版本，得 19.44.35229（2022\\Enterprise
     工具集），据此判定 `VERIFICATION_BUILD.md` §0 声称的 19.51.36257 与
     `…\\18\\BuildTools\\…` 路径失配，并改了文档。**这是误报**：
     `vswhere -latest` 选中的就是 `18\\BuildTools`，其 cl.exe 正是
     **19.51.36257**，vcvars 路径也存在。改动已全部回退，文档原本正确。
[根因] 本机装了多套 MSVC（18\\BuildTools 与 2022\\Enterprise 并存），
     `PATH` 上的 `cl.exe` 与脚本实际选中的不是同一套。用 `command -v`
     核对一个"由脚本发现的工具链"必然张冠李戴。
[判据] ① 核对文档声称的工具链时，**必须复现文档/脚本自己的选择逻辑**
     （此处为 `vswhere -latest -requires …VC.Tools.x86.x64 -property
     installationPath`），再对该路径下的二进制取版本；② 禁止用
     `command -v <tool>` 代替，除非文档声称的就是 PATH 解析结果；
     ③ 报告"失配"前，先确认对比的双方是同一套工具链。
[实测] 回退后与原文逐字一致；`vswhere -latest` → `18\\BuildTools`，
     cl.exe 19.51.36257；PATH 上的 cl.exe 19.44.35229（另一套）。
[同族] D-486（引用不存在的产物目录）、D-487（变异选错对象）——
     同类"取证口径错误导致误判"。"""

if old2 in s2:
    s2 = s2.replace(old2, new2, 1)
    print('D-496 corrected')
else:
    print('D-496 PATTERN NOT FOUND')

io.open(p, 'w', encoding='utf-8', newline='').write(s)
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)

