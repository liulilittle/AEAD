# SP231 — 端到端跑完 SP227 只做过语法核对的门禁；修好一处自引入的回归

## 动机

SP227 把 9 个脚本的临时目录从 WSL `/tmp` 改到 `$ROOT/.opencode/tmp/`（遵守 AGENTS.md
"禁止使用系统 TEMP"），但只做了 `bash -n`，**没有端到端重跑**。本轮补上，并暴露了
那处改动引入的一个真实回归。

## 一、五个门禁端到端结果

| 门禁 | 结果 |
|---|---|
| `install-consume.sh` | **RESULT: PASS（EXIT=0）**——`aeadConfig.cmake`/`aeadConfigVersion.cmake` 在位、公共头 `installed=42 source=42`、下游消费者配置+构建+运行 **2/2 PASS** |
| `install-consume-selftest.sh` | **7 as expected, 0 unexpected（EXIT=0）**——5 个负控各自把 gate 弄红（rc=1），恢复后基线 rc=0 |
| `thread-safety.sh` | **RESULT: PASS（EXIT=0）**——4 run / 4 passed，`halt_on_error=1`，1001 个插桩点，无 race |
| `tls1011-interop.sh` | **matrix: pass=16 fail=0（EXIT=0）**——8 个 suite × 2 方向，TLS 1.0/1.1 对 OpenSSL 3.0.13 |
| `tls1011-extra-interop.sh` | 修复后 **matrix: pass=13 fail=0（EXIT=0）**——含 2A/2B/2C 三处重协商 |

## 二、回归：`/mnt/f` 上建不了 FIFO（D-480）

`tls1011-extra-interop.sh` 第一次跑在重协商段直接失败：

```
mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported
```

根因：SP227 把该脚本的 `WORK` 从 WSL `/tmp`（ext4，支持 POSIX 命名管道）改到
`$ROOT/.opencode/tmp/...`，而仓库在 `/mnt/f`（Windows  NTFS 经 9p/drvfs 挂载），
**不支持 `mkfifo`**。这是 SP227 的改动引入的回归，不是环境偶发。

**修法**：把三处 FIFO 换成**匿名管道**——它不依赖文件系统，且同样提供"stdin 不会
立刻 EOF"的性质（这正是原注释里选 FIFO 而非普通文件的理由）：

- `run_pty()` 去掉 `< "$sched"`，调度改为从管道进入：`{ ...writer...; } | run_pty ...`；
- 2A/2B 的 writer 子 shell 直接管道给 `run_pty`；
- 2C 用进程替换 `openssl s_server ... < <( sleep 2.0; printf 'r\n'; sleep 15 ) &`
  取代 `exec 9>"$fifo"` 的写法。

验证：脚本 **pass=13 fail=0**，三处重协商全部通过；`grep -c mkfifo` 仅剩注释中的
两处说明文字，无实际调用；`bash -n` 通过。

## 三、副作用

- 未改动任何 `src/`/`tests/`，仅一个脚本；`build-deliver` 不受影响（本轮未重跑，
  上一轮 SP230 已验 124/124）。
- `install-consume` 会在 `.opencode/tmp/install-consume{,-build}` 下留安装/消费端
  构建树，属预期产物。

## 未验证

- 其余 TLS 互操作门禁（`tls12-*`、`tls13-*`、`tls12-psk`、`tls12-resume`、
  `ssl3-*`、`sp5-tls-gate` 等）本轮未跑。
- MSVC 腿（无 cl.exe）。
