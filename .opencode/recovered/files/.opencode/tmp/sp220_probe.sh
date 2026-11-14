set -u
cd /mnt/f/AEAD || exit 1
for d in build-c0-san build/wsl-debug-native-san build-c0-debug build-wsl-debug-native-san; do
    if [ -d "$d" ]; then
        echo "$d  $(date -r "$d" +%Y-%m-%d_%H:%M)  $(ls "$d" | wc -l) entries"
    else
        echo "$d  ABSENT"
    fi
done
echo "--- sanitizer flags in CMakeLists:"
grep -n 'AEAD_SANITIZE' CMakeLists.txt | head -12

