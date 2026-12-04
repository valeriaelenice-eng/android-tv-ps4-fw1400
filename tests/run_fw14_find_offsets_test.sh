#!/bin/bash
# Teste direto de find_offsets_by_fw(1400) - artefato de teste FW14.00.
# Compila o main-aio.c REAL de staging (com a fw_table REAL de fw_offsets.h
# v25.2) junto com um main() de teste, em GCC e Clang, e roda os dois.
# Uso: ./run_fw14_find_offsets_test.sh   (a partir de qualquer diretorio)
# Exit 0 somente se GCC e Clang passarem em todas as 15 checagens.
set -e
STAGING="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d /tmp/fw14_find_offsets.XXXXXX)"
trap 'rm -rf "$WORK"' EXIT
cp -a "$STAGING/loader/linux" "$WORK/linux"
mkdir -p "$WORK/linux/test-include/sys"
cp "$STAGING/tests/fcntl.h" "$STAGING/tests/thr.h" "$STAGING/tests/sysctl.h" "$WORK/linux/test-include/sys/"
cp "$STAGING/tests/test_find_offsets_fw1400.c" "$WORK/linux/"
cd "$WORK/linux"
for CC in gcc clang; do
  echo "=== $CC ==="
  "$CC" -I test-include -ffunction-sections -DVRAM_MB_DEFAULT=1024 -DVRAM_MB_MIN=32 -DVRAM_MB_MAX=4096 test_find_offsets_fw1400.c -Wl,--gc-sections -o "$WORK/test_$CC"
  "$WORK/test_$CC"
done
echo "RESULT: find_offsets_by_fw(1400) ALL PASS (gcc + clang)"
