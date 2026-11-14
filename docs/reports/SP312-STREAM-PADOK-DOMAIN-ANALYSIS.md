# SP312 — `stream_pad_ok` 的 `diff` 域分析与 SP310 定性修正

## 背景

SP310 判定 `>> 31` → `>> 30` 为「测试盲区」。SP311 验证 `aead_ct_memcmp`
的 `diff` 域为 `0..0xFF`（字节异或或），对该域 `>> 30` 与 `>> 31` 等价。
本轮验证 `aead_stream.c` 的 `stream_pad_ok` 的 `diff` 域。

## 一、分析

`stream_pad_ok` 的 `diff` 构造：

```c
diff |= (uint32_t)(buf[len - i] ^ (uint8_t)pad) & in_pad;
```

`buf[...] ^ pad` 是**字节异或**（≤ `0xFF`），`& in_pad` 保留位 → `diff`
仍是**按位或的字节值**，故 `diff ∈ 0..0xFF`。

**结论**：两处调用点（`aead_ct_memcmp` 与 `stream_pad_ok`）的 `diff` 域
**相同**（`0..0xFF`），`>> 30` 与 `>> 31` 对该域**等价**。SP310 定性**错误**。

## 二、新增测试

`tests/modes/test_modes.c` 新增 `modes_pkcs7_unpad_all_pads_and_positions`：
遍历所有合法 `pad`（1..16）与所有损坏位置，验证合法块接受、损坏块拒绝。

## 三、结果

- `modes_pkcs7` PASS；
- 全量 **124/124 全过**；
- `>> 30` 变异**存活**（等价，符合预期）。

## 四、C0

构建零错误零警告；17 个门禁全部 PASS。

## 五、未验证

- 未验证 `stream_pad_ok` 的 `in_pad` 掩码是否可能产生 `diff > 0xFF`
  （当前 `in_pad` 为 `0xFFFFFFFF`，但 XOR 值 ≤ `0xFF`，故 `diff ≤ 0xFF`）。
