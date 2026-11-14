
























































































    'ivb[0] ^ (0x01010001ull ^ (uint64_t)outlen)' || fails=$((fails+1))

# 5. MD5 rotation table entry.
mutate "md5-s3" src/soft/md5_soft.c \
    '    6u, 10u, 15u, 21u,  6u, 10u, 15u, 21u,' \
    '    6u, 10u, 15u, 21u,  6u, 10u, 15u, 22u,' || fails=$((fails+1))

echo
if [ "$fails" -ne 0 ]; then
    echo "RESULT: FAIL ($fails mutation(s) not detected or not restored)"
    exit 1
fi
echo "RESULT: PASS (5 mutations red, 5 restores green)"
exit 0
