# SP434 — SP432/SP433 遗留项补验

## 背景

SP433 遗留：`sp4_p1305_msg` 内容、`check_ctr_cbc` CBC 部分、
`sp4_check_gcm_fused` 组合逻辑。

## 一、排查结论

- **`sp4_p1305_msg`**（`src/sp4/sp4_selftest.c`）：字符数组
  `'C','r','y',...,'p'` = "Cryptographic Forum Research Group"（34B），
  == RFC 8439 §2.5.2 消息 ✓；
- **`check_ctr_cbc`**（`src/arm/selftest.c`）：
  - CTR：9 长度 × 计数器进位边界（`0xfffffffd` 种子）+ IV 一致性；
  - CBC：encrypt+decrypt 双向 × soft 一致性 + IV 一致性；
  - 全部失败路径 `secure_zero(rk)`；
- **`sp4_check_gcm_fused`**（`src/sp4/sp4_selftest.c`）：
  - `gcm_fused` 输出 == `aes_ctr` 输出；
  - `gcm_fused` 计数器 == `aes_ctr` 计数器；
  - `gcm_fused` GHASH 累加 == 独立 `ghash` 累加；
  - NULL 时跳过（无发布即无检查）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `check_ctr_cbc` 的 CTR 与 CBC 在同一 `rk` 下的独立性（共享密钥调度）；
- 未验证 `sp4_check_gcm_fused` 的 `drk` 未使用（`(void)drk` 占位）。
