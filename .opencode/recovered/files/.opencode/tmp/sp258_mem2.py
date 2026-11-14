import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-533 单项上限挡不住组合爆炸——工作量的度量是乘积，不是单值
[症状] SP257 给 `--reps`（≤10000）与 `--lengths`（≤4 MiB）各设上限后，
     `--reps 10000 --lengths 4194304` **两项都合法**却 TIMEOUT>120 s；
     `--reps 10000 --lengths 1048576` TIMEOUT>60 s。
[根因] 上限按**单值**设定，而工作量 = `reps × length × 算法数`——
     两个"中等"值的乘积可以极大。
[判据] ① 对"工作量"类参数，除单项上限外必须加**乘积上限**；
     ② 乘积检查必须放在**所有相关选项解析完之后**（顺序无关）；
     ③ 判据：乘积上限同样要**实测**（本轮 10^10 太松、10^9 合适），
     且错误信息**点名两个值**（`--reps X x --lengths Y exceeds ...`）；
     ④ 与 D-532 递进：格式 → 单项量级 → 组合量级，三层缺一不可。
[实测] 加 `BENCH_MAX_WORK = 1000 × 1 MiB` 后超限 4 例全部 rc=2；
     默认/`10000×64`/`3×4 MiB` 全部 rc=0；ctest 4/4。
[同族] D-531（上限实测）、D-532（合法数字挂死）、D-530（挂死判失败）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **An individual cap does not bound a product.** After capping `--reps` at "
    "10000 and `--lengths` at 4 MiB separately, `--reps 10000 --lengths 4194304` "
    "was legal on both counts yet timed out beyond 120 s — work is `reps × length × "
    "algorithms`, so two medium values multiply into a hang. Add a combined cap, "
    "check it **after** all related options are parsed (order-independent), and "
    "name both values in the error. The product cap must also be measured: 10^10 "
    "was too loose, 10^9 (1000 × 1 MiB, ~a minute) was adopted (SP258, D-533).\n"
)
marker = "- **An upper bound must be measured, not guessed"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

