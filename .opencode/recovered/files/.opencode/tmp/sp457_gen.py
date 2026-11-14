import hashlib
h = hashlib.sha3_256(b"abc").digest()
print("static const uint8_t want[32] = {")
for i in range(0, 32, 8):
    chunk = ",".join("0x%02x" % b for b in h[i:i+8])
    print("    %s," % chunk)
print("};")

