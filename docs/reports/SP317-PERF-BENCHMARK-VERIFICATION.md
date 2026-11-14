# SP317 — 性能基准验证

## 背景

SP316 收尾候选：性能基准验证（`bench_*` 6 个测试）。

## 一、验证

| 项目 | 结果 |
|---|---|
| `bench_*` ctest（6 个） | **6/6 PASS**（16.27 s） |
| `check-floor-model.py` | **ALL PASS**（每个 floor 与 model 一致） |
| `perf-floor-gate.sh --suites core --primitives ghash` | **PASS**（ratio=1.0064） |

`perf-floor-gate` 明细：correctness 10/10，negative 3/3，performance 1/1，
report 落 `build/perf-floor-gate/REPORT.md`。

## 二、结论

**无缺陷**。性能 floor 无回归。

## 三、C0

构建零错误零警告；17 个门禁全部 PASS。

## 四、未验证

- 未验证其他原语（`sm4-ctr`、`aes-ctr` 等）的 perf-floor；
- 未验证跨架构（ARM/x86）的性能一致性。
