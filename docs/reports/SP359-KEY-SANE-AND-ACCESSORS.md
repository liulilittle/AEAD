# SP359 — `aead_key_sane` 与 key 访问器非法输入处理审查

## 背景

SP358 同族——扫描 `aead_key_sane` 与 key 访问器的非法输入处理。

## 一、排查结论

- **`aead_key_sane`**（`aead_core.c:425-429`）：三重检查
  （`key_ctx != NULL` + `aead_hdr_sane` + `kind == AEAD_CTX_KIND_KEY`）；
- **访问器非法输入的安全默认**：
  - `aead_key_cipher` → `AEAD_CIPHER_NONE`（`:431-438`）；
  - `aead_key_backend` → `AEAD_BACKEND_AUTO`（`:440-447`）；
  - `aead_key_rounds` → `0`（`:449-456`）；
- **`aead_key_clear`**（`:458-463`）：NULL 安全（直接返回）；
- **测试覆盖**（`tests/soft/test_core_utils.c:402-406,478-500`）：
  - 未初始化 → `FREE`/`NONE`/`AUTO`/`0`；
  - `aead_hdr_init` 后 → `KEY`/`READY`/`AES_256`/`SOFT`/`14`；
  - AES-192/SM4 变体回读；
- **运行验证**：`ctest -R soft_core` **PASS**（0.01 s）。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead_key_clear` 对**部分初始化**上下文的擦除完整性（应全零）；
- 未验证 `aead_key_sane` 对 `kind == AEAD_CTX_KIND_SIV_KEY` 的拒绝（SIV 用
  独立 key 结构）。
