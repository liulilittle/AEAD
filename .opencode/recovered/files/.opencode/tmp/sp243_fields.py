import io
# Show the exact field split for the line the helper must match.
line = 'dispatch: SHA-512     -> avx2'
print(repr(line.split()))
print('fields:', line.split())

