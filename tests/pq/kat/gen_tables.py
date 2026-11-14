q = 3329


def br(i):
    return int(format(i, "07b")[::-1], 2)


z = [pow(17, br(i), q) for i in range(128)]
g = [pow(17, 2 * br(i) + 1, q) for i in range(128)]


def emit(name, a):
    print("static const uint16_t %s[128] = {" % name)
    for i in range(0, 128, 8):
        print("    " + ", ".join("%4d" % v for v in a[i:i + 8]) + ",")
    print("};")


emit("ZETAS", z)
print()
emit("GAMMAS", g)
