Q = 3329


def compress(x, d):
    return (((x << d) + Q // 2) // Q) & ((1 << d) - 1)


def decompress(y, d):
    return (y * Q + (1 << (d - 1))) >> d


for d in (1, 4, 5, 10, 11):
    bad = [y for y in range(1 << d) if compress(decompress(y, d), d) != y]
    print("d=%2d  compress(decompress(y))==y for all y: %s  (%d bad)"
          % (d, not bad, len(bad)))
    print("     decompress(0)=%d decompress(1)=%d" % (decompress(0, d), decompress(1, d)))
