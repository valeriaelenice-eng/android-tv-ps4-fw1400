#!/usr/bin/env bash
# FW14 gates-removed regression test (replaces run_fw14_failclosed_test.sh,
# retired 2026-12-04).
#
# 2026-12-04 (owner decision): the FW14.00 fail-closed gate was removed at the
# owner's explicit request after the risks were explained. The old test
# asserted that FW14.00 refuses to boot; that behavior no longer exists, so
# the old test is retired (see run_fw14_failclosed_test.sh.retired_20261204).
# This replacement affirms the new behavior instead: no FW14 refusal strings
# remain in the FW14.00 production binary, and sys_kexec / kernel_hook_install
# reach the live boot/patch path instead of returning EINVAL immediately.
# Offline host-only test. Never contacts or modifies a PS4.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
COMMON="$ROOT/ps4-kexec-common"
TMP="$(mktemp -d /tmp/v252-fw14-gates-removed.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

echo "[1/4] Building FW 14.00 production variant (gates removed)"
make -B -C "$COMMON" FW_DEFINE=PS4_14_00 BUILD_DIR="$TMP/fw1400" >"$TMP/fw1400.log" 2>&1

echo "[2/4] Building FW 13.52 control variant"
make -B -C "$COMMON" FW_DEFINE=PS4_13_52 BUILD_DIR="$TMP/fw1352" >"$TMP/fw1352.log" 2>&1

echo "[3/4] Checking FW14 refusal strings are ABSENT from the FW14 binary"
if strings "$TMP/fw1400/kexec.bin" | grep -Fq "sys_kexec: FW14.00 boot disabled until safe shutdown hook is integrated"; then
    echo "FAIL: FW14 sys_kexec refusal string still present"
    exit 1
fi
if strings "$TMP/fw1400/kexec.bin" | grep -Fq "kernel_hook_install: refusing FW14.00 inline hook; safe SMP patch path not integrated"; then
    echo "FAIL: FW14 hook refusal string still present"
    exit 1
fi

if strings "$TMP/fw1352/kexec.bin" | grep -Eq "sys_kexec: FW14.00|refusing FW14.00"; then
    echo "FAIL: FW14 gate leaked into FW13.52"
    exit 1
fi

echo "[4/4] Checking FW14 sys_kexec and kernel_hook_install reach the live path"
python3 - "$TMP/fw1400/kernel.o" "$TMP/fw1400/kexec.o" <<'PY'
import re
import subprocess
import sys

def body(path, symbol):
    out = subprocess.check_output(
        ["objdump", "-dr", "-Mintel", path],
        text=True,
    )
    match = re.search(
        rf"<{re.escape(symbol)}>:\n(.*?)(?=\n\n|\Z)",
        out,
        re.S,
    )
    if not match:
        raise SystemExit(f"FAIL: missing symbol {symbol} in {path}")
    return match.group(1)

hook = body(sys.argv[1], "kernel_hook_install")
for expected in (
    "write_protect_disable",
    "wbinvd",
):
    if expected not in hook:
        raise SystemExit(f"FAIL: FW14 hook body does not reach {expected}")

entry = body(sys.argv[2], "sys_kexec")
for expected in (
    "kernel_alloc_contig",
    "firmware_extract",
    "kernel_hook_install",
):
    if expected not in entry:
        raise SystemExit(f"FAIL: FW14 sys_kexec does not reach {expected}")

if "mov    eax,0x16" in entry:
    raise SystemExit("FAIL: FW14 sys_kexec still returns EINVAL immediately")

print("PASS: FW14 sys_kexec reaches allocation, firmware extract and hook install")
print("PASS: FW14 kernel_hook_install reaches the live patch sequence")
PY

echo "PASS: FW14 gates-removed regression test"
