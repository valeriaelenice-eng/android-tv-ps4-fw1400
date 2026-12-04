#!/usr/bin/env python3
"""Remove FW14.00 fail-closed gates, by explicit owner decision 2026-12-04.
Backs up first, asserts every pattern matches exactly once BEFORE writing.
Run on the user's WSL machine. Paths are the Windows project via /mnt/c.
"""
import hashlib
import pathlib
import re
import shutil
import sys

BASE = pathlib.Path("/mnt/c/Users/<usuario>/Desktop/projeto do meu pai/Android tv 13/INTEGRACAO_V252_FW1400_20261130")
PROJ = pathlib.Path("/mnt/c/Users/<usuario>/Desktop/projeto do meu pai/Android tv 13")
DEV = pathlib.Path("~/android-tv-dev/linux/ps4-kexec-common/kernel.c")
BACKUP = BASE / "BACKUP_REMOCAO_TRAVAS_20261204"

FILES = {
    "prod_kernel": BASE / "ps4-kexec-common/kernel.c",
    "prod_kexec": BASE / "ps4-kexec-common/kexec.c",
    "stag_kernel": BASE / "EXPERIMENTAL_AUDIT/ps4-kexec-common/kernel.c",
    "dev_kernel": DEV,
}

NOTE = ("/* NOTE 2026-12-04 (owner decision): FW14.00 fail-closed gate removed "
        "at the owner's explicit request, after the risks were explained "
        "(rendezvous without timeout, no safe rollback after SHUTTING_DOWN, "
        "kernel_map without runtime proof, thread+0x3fc provisional, TLB "
        "teardown FreeBSD semantics unproven on Orbis, UFS2 write). "
        "Risks remain: see FASE_REMOCAO_TRAVAS_FW1400_20261204.md. */\n")

def sha(p):
    return hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()

def sub_once(text, pattern, repl, label):
    m = list(re.finditer(pattern, text, re.DOTALL))
    if len(m) != 1:
        raise SystemExit(f"ABORT: pattern {label} matched {len(m)} times (expected 1)")
    return text[:m[0].start()] + repl + text[m[0].end():]

def main():
    for p in FILES.values():
        if not p.exists():
            raise SystemExit(f"ABORT: missing {p}")
    BACKUP.mkdir(parents=True, exist_ok=True)
    (BACKUP / "prod").mkdir(exist_ok=True)
    (BACKUP / "staging").mkdir(exist_ok=True)
    (BACKUP / "android-tv-dev").mkdir(exist_ok=True)
    (BACKUP / "docs").mkdir(exist_ok=True)

    copies = [
        (FILES["prod_kernel"], BACKUP / "prod/kernel.c"),
        (FILES["prod_kexec"], BACKUP / "prod/kexec.c"),
        (FILES["stag_kernel"], BACKUP / "staging/kernel.c"),
        (FILES["dev_kernel"], BACKUP / "android-tv-dev/kernel.c"),
        (BASE / "PROGRESSO.md", BACKUP / "docs/PROGRESSO_integracao.md"),
        (PROJ / "PROGRESSO.md", BACKUP / "docs/PROGRESSO_raiz.md"),
        (BASE / "PLANO_TESTE_HARDWARE_FW1400_20261204.md", BACKUP / "docs/PLANO_TESTE_HARDWARE_FW1400_20261204.md"),
        (BASE / "PATCH_FW14_FAIL_CLOSED.patch", BACKUP / "docs/PATCH_FW14_FAIL_CLOSED.patch"),
    ]
    before_lines = []
    for src, dst in copies:
        shutil.copy2(src, dst)
        before_lines.append(f"{sha(src)}  {src}\n")
    (BACKUP / "SHA256SUMS_BEFORE.txt").write_text("".join(before_lines))
    print("backup done")

    texts = {k: p.read_text() for k, p in FILES.items()}

    # 1. Production kernel.c — kernel_hook_install gate (lines ~184-194)
    texts["prod_kernel"] = sub_once(texts["prod_kernel"],
        r"#if defined\(PS4_14_00\)\n\s+/\*\n\s+\* FW 14\.00 fail-closed gate:\n\s+\* the legacy 5-byte/14-byte inline detour has no verified instruction\n\s+\* relocation, trampoline chaining, or interrupted-RIP rendezvous\.\n\s+\* Refuse every inline hook on this firmware until the replacement path\n\s+\* has passed the dedicated FW14 validation suite\.\n\s+\*/\n\s+kern\.printf\(\"kernel_hook_install: refusing FW14\.00 inline hook; safe SMP patch path not integrated\\n\"\);\n\s+return 0;\n#endif\n",
        NOTE, "prod_kernel gate")

    # 2. Production kexec.c — sys_kexec EINVAL gate (lines ~126-133)
    texts["prod_kexec"] = sub_once(texts["prod_kexec"],
        r"#if defined\(PS4_14_00\)\n\s+/\*\n\s+\* Refuse FW14 before changing GPU clocks, allocating memory, or touching\n\s+\* the shutdown hook\. The current v25\.2 hook is not SMP-safe on this FW\.\n\s+\*/\n\s+kern\.printf\(\"sys_kexec: FW14\.00 boot disabled until safe shutdown hook is integrated\\n\"\);\n\s+return EINVAL;\n#endif\n",
        NOTE, "prod_kexec gate")

    # 3a. Staging kernel.c — exclusion of SMP patch context for FW14 (line ~416)
    texts["stag_kernel"] = sub_once(texts["stag_kernel"],
        r"#if !defined\(PS4_14_00\) \|\| defined\(ENABLE_EXPERIMENTAL_FW14_HOOK\)\n",
        "/* NOTE 2026-12-04 (owner decision): SMP patch context now compiled for all firmwares, including FW14.00. Former guard: #if !defined(PS4_14_00) || defined(ENABLE_EXPERIMENTAL_FW14_HOOK) */\n",
        "stag_kernel exclusion guard")
    # 3b. Staging kernel.c — matching #endif after kernel_hook_installed (line ~527)
    texts["stag_kernel"] = sub_once(texts["stag_kernel"],
        r"static u8 kernel_hook_installed\[KERNEL_HOOK_MAX_SIZE\];\n#endif\n\nint kernel_hook_install_with_commit",
        "static u8 kernel_hook_installed[KERNEL_HOOK_MAX_SIZE];\n\nint kernel_hook_install_with_commit",
        "stag_kernel exclusion endif")
    # 3c. Staging kernel.c — install_with_commit fail-closed refusal (lines ~533-551)
    texts["stag_kernel"] = sub_once(texts["stag_kernel"],
        r"#if defined\(PS4_14_00\) && !defined\(ENABLE_EXPERIMENTAL_FW14_HOOK\)\n\s+/\*\n\s+\* The FW14\.00 dump proves that both known hook prologues are cut by the\n\s+\* current 5-byte and 14-byte detours\. Staging now validates that the\n\s+\* stolen span relocates to a candidate trampoline\n\s+\* \(x86_span_relocatable, host-tested on the real FW14 ICC prologue\)\n\s+\* and invalidates the patched pages on every CPU via the rendezvous\n\s+\* teardown, but trampoline chaining as an execution path and\n\s+\* interrupted-RIP handling for a live trampoline are still not\n\s+\* implemented, so refusing every inline hook on this firmware\n\s+\* \(without ENABLE_EXPERIMENTAL_FW14_HOOK\) remains the only safe\n\s+\* behavior\. This gate is NOT removed by this change\.\n\s+\*/\n\s+\(void\)target;\n\s+\(void\)patch_site;\n\s+if \(kern\.printf\)\n\s+kern\.printf\(\"kernel_hook_install: refusing FW14\.00 inline hook; safe relocation/RIP handling unavailable\"\);\n\s+return 0;\n#else\n",
        NOTE, "stag_kernel install gate")
    # 3d. Staging kernel.c — kernel_hook_remove fail-closed refusal (lines ~678-...)
    texts["stag_kernel"] = sub_once(texts["stag_kernel"],
        r"#if defined\(PS4_14_00\) && !defined\(ENABLE_EXPERIMENTAL_FW14_HOOK\)\n\s+/\*\n\s+\* kernel_hook_install\(\) refuses every FW14\.00 inline hook, so this\n\s+\* firmware build has no hook state or patch bytes to restore\.\n\s+\*/\n\s+return 1;\n#else\n",
        NOTE, "stag_kernel remove gate")

    # 4a. android-tv-dev kernel.c — exclusion of SMP patch context for FW14 (line ~355)
    texts["dev_kernel"] = sub_once(texts["dev_kernel"],
        r"#if !defined\(PS4_14_00\)\nstruct kernel_hook_patch_context",
        "/* NOTE 2026-12-04 (owner decision): SMP patch context now compiled for all firmwares, including FW14.00. Former guard: #if !defined(PS4_14_00) */\nstruct kernel_hook_patch_context",
        "dev_kernel exclusion guard")
    # 4b. android-tv-dev kernel.c — matching #endif before kernel_hook_install
    texts["dev_kernel"] = sub_once(texts["dev_kernel"],
        r"static u8 kernel_hook_installed\[KERNEL_HOOK_MAX_SIZE\];\n#endif\n\nint kernel_hook_install",
        "static u8 kernel_hook_installed[KERNEL_HOOK_MAX_SIZE];\n\nint kernel_hook_install",
        "dev_kernel exclusion endif")
    # 4c. android-tv-dev kernel.c — install gate (lines ~449-460)
    texts["dev_kernel"] = sub_once(texts["dev_kernel"],
        r"#if defined\(PS4_14_00\)\n\s+/\*\n\s+\* The FW14\.00 dump proves that both known hook prologues are cut by the\n\s+\* current 5-byte and 14-byte detours\. Until instruction relocation,\n\s+\* trampoline chaining and interrupted-RIP handling are implemented,\n\s+\* refusing every inline hook on this firmware is the only safe behavior\.\n\s+\*/\n\s+\(void\)target;\n\s+\(void\)patch_site;\n\s+if \(kern\.printf\)\n\s+kern\.printf\(\"kernel_hook_install: refusing FW14\.00 inline hook; safe relocation/RIP handling unavailable\"\);\n\s+return 0;\n#else\n",
        NOTE, "dev_kernel install gate")
    # 4d. android-tv-dev kernel.c — remove gate (lines ~522-527)
    texts["dev_kernel"] = sub_once(texts["dev_kernel"],
        r"#if defined\(PS4_14_00\)\n\s+/\*\n\s+\* kernel_hook_install\(\) refuses every FW14\.00 inline hook, so this\n\s+\* firmware build has no hook state or patch bytes to restore\.\n\s+\*/\n\s+return 1;\n#else\n",
        NOTE, "dev_kernel remove gate")

    # Write back
    for k, p in FILES.items():
        p.write_text(texts[k])
    after_lines = []
    for src, _ in copies:
        after_lines.append(f"{sha(src)}  {src}\n")
    (BACKUP / "SHA256SUMS_AFTER.txt").write_text("".join(after_lines))
    print("edits done")
    for k, p in FILES.items():
        print(k, sha(p))

if __name__ == "__main__":
    main()
