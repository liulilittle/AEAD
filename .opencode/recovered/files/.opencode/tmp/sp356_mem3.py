import io

p = '.opencode/memory.md'
s2 = io.open(p, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_ctx_state` is dead code: declared `AEAD_API` in `aead_common.h:456` '
    'but called nowhere.** `aead_ctx_kind_of` is used by `aead.hpp` (7 sites) and '
    '`aead_key_sane` (`aead_core.c:428`) but has no direct test. A public helper '
    'with no caller may be API surface, but an indexed-return helper with no test '
    'leaves its error path unverified (SP356, D-683).\n'
)
if not s2.endswith('\n'):
    s2 += '\n'
# insert before the last existing bullet block (find last "- **" marker)
idx = s2.rfind("\n- **")
if idx == -1:
    s2 += bullets
else:
    s2 = s2[:idx] + bullets + s2[idx:]
io.open(p, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

