# SP314 — 极性反转变异验证（`1u - f(v)` → `f(v)`）

## 背景

SP313 验证 `& 2u` 非等价变异被 KILLED。本轮验证极性反转。

## 一、变异

```c
return (int)(1u - aead_ct_is_zero_u32(diff));   // 原：相等报 0
return (int)(aead_ct_is_zero_u32(diff));        // 变异：相等报 1
```

→ 反转 `aead_ct_memcmp` 返回值（相等报 1，不等报 0）。

## 二、结果

| 变异 | ctest | 结论 |
|---|---|---|
| 极性反转 | rc=8 | **KILLED**（`core_ct_memcmp_polarity` 拦截） |
| 还原后 | rc=0 | 全过 |

## 三、结论

`core_ct_memcmp_polarity` 是**唯一**防止机械替换把比较变成伪造接受的
守卫（`test_core_utils.c` 文件头注释所述）。变异测试确认其有效性。

## 四、C0

构建零错误零警告；17 个门禁全部 PASS。

## 五、未验证

- 未验证 `aead_tag_equal`（包装 `aead_ct_memcmp`）的极性反转是否也被
  拦截（可能有独立测试）。
