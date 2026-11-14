p = 'src/core/aead_core.c'
s = open(p).read()
anchor = """    a = (uintptr_t)p;
    b = (uintptr_t)q;
    if (a <= b) {
        return (b - a) < len;
    }
    return (a - b) < len2;
}"""
mut = """    a = (uintptr_t)p;
    b = (uintptr_t)q;
    if (a == b) {
        return 0;
    }
    if (a <= b) {
        return (b - a) < len;
    }
    return (a - b) < len2;
}"""
assert s.count(anchor) == 1, 'anchor not unique'
open(p, 'w').write(s.replace(anchor, mut, 1))
print('mutant applied: a==b -> 0')

