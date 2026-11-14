# SP315 — `aead_tag_equal` 包装层极性反转验证

## 背景

SP314 验证 `aead_ct_memcmp` 极性反转被 KILLED。本轮验证其包装层
`aead_tag_equal`（`src/aead/aead_common.c`）。

## 一、变异

```c
return aead_ct_memcmp(a, b, len);      // 原：相等报 0
return 1 - aead_ct_memcmp(a, b, len);  // 变异：相等报 1（伪造接受）
```

## 二、结果

| 变异 | ctest | 结论 |
|---|---|---|
| `aead_tag_equal` 极性反转 | rc=8 | **KILLED**（AEAD open() 测试拦截） |
| 还原后 | rc=0 | 全过 |

## 三、结论

`aead_tag_equal` 继承 `aead_ct_memcmp` 的极性契约；反转它会导致**伪造
接受**（错误 tag 被接受）。AEAD open() 路径的测试拦截了该变异。

## 四、C0

构建零错误零警告；17 个门禁全部 PASS。

## 五、未验证

- 未验证 `aead_tag_equal` 是否被 TLS 路径的 tag 比较使用（可能有额外测试）。
