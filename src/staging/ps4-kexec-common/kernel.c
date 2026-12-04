/*
 * ps4-kexec - a kexec() implementation for Orbis OS / FreeBSD
 *
 * Copyright (C) 2015-2016 shuffle2 <godisgovernment@gmail.com>
 * Copyright (C) 2015-2016 Hector Martin "marcan" <marcan@marcan.st>
 *
 * This code is licensed to you under the 2-clause BSD license. See the LICENSE
 * file for more information.
 */

#include "kernel.h"
#include "string.h"
#include "elf.h"
#include "x86.h"
#include "x86_patch.h"
#include "kernel_hook_rendezvous_patch.h"
#include "../magic.h"

struct ksym_t kern;
int (*early_printf)(const char *fmt, ...) = NULL;

#define eprintf(...) do { if (early_printf) early_printf(__VA_ARGS__); } while(0)

#ifdef NO_SYMTAB

#define RESOLVE_NOERR(name) do { \
    if (kern_off_ ## name == 0) { \
        kern.name = 0; \
    } else { \
        kern.name = (void *)(kern.kern_base + kern_off_ ## name); \
    } \
} while (0);

#define RESOLVE(name) do { \
    if (kern_off_ ## name == 0) { \
        return 0; \
    } \
    RESOLVE_NOERR(name) \
} while (0);

#else

#define KERNSIZE    0x2000000

static const u8 ELF_IDENT[9] = "\x7f" "ELF\x02\x01\x01\x09\x00";
static Elf64_Sym *symtab;
static char *strtab;
static size_t strtab_size;

static Elf64_Ehdr *find_kern_ehdr(void)
{
    // Search for the kernel copy embedded in ubios, then follow it to see
    // where it was relocated to
    for (uintptr_t p = kern.kern_base; p < kern.kern_base + KERNSIZE; p += PAGE_SIZE) {
        Elf64_Ehdr *ehdr = (Elf64_Ehdr *)p;
        if (!memcmp(ehdr->e_ident, ELF_IDENT, sizeof(ELF_IDENT))) {
            for (size_t i = 0; i < ehdr->e_phnum; i++) {
                Elf64_Phdr *phdr = (Elf64_Phdr *)(p + ehdr->e_phoff) + i;
                if (phdr->p_type == PT_PHDR) {
                    return (Elf64_Ehdr *)(phdr->p_vaddr - ehdr->e_phoff);
                }
            }
        }
    }
    return NULL;
}

static Elf64_Dyn *elf_get_dyn(Elf64_Ehdr *ehdr)
{
    Elf64_Phdr *phdr = (Elf64_Phdr *)((uintptr_t)ehdr + ehdr->e_phoff);
    for (size_t i = 0; i < ehdr->e_phnum; i++, phdr++) {
        if (phdr->p_type == PT_DYNAMIC) {
            return (Elf64_Dyn *)phdr->p_vaddr;
        }
    }
    return NULL;
}

static int elf_parse_dyn(Elf64_Dyn *dyn)
{
    for (Elf64_Dyn *dp = dyn; dp->d_tag != DT_NULL; dp++) {
        switch (dp->d_tag) {
            case DT_SYMTAB:
                symtab = (Elf64_Sym *)dp->d_un.d_ptr;
                break;
            case DT_STRTAB:
                strtab = (char *)dp->d_un.d_ptr;
                break;
            case DT_STRSZ:
                strtab_size = dp->d_un.d_val;
                break;
        }
    }
    return symtab && strtab && strtab_size;
}

void *kernel_resolve(const char *name)
{
    for (Elf64_Sym *sym = symtab; (uintptr_t)(sym + 1) < (uintptr_t)strtab; sym++) {
        if (!strcmp(name, &strtab[sym->st_name])) {
            eprintf("kern.%s = %p\n", name, (void*)sym->st_value);
            return (void *)sym->st_value;
        }
    }
    eprintf("Failed to resolve symbol '%s'\n", name);
    return NULL;
}

#define RESOLVE_NOERR(name) (kern.name = kernel_resolve(#name))
#define RESOLVE(name) if (!RESOLVE_NOERR(name)) return 0;

#endif

static int resolve_symbols(void)
{
    RESOLVE(printf);
    RESOLVE(snprintf);
    early_printf = kern.printf;
    RESOLVE(copyin);
    RESOLVE(copyout);
    RESOLVE(copyinstr);
    RESOLVE(kernel_map);
    RESOLVE(kernel_pmap_store);
    RESOLVE_NOERR(mp_ncpus);
    RESOLVE(kmem_alloc_contig);
    RESOLVE(kmem_free);
    RESOLVE(pmap_extract);
    RESOLVE(pmap_protect);
    RESOLVE(sysent);
    RESOLVE(sched_pin);
    RESOLVE(sched_unpin);
    RESOLVE(smp_rendezvous);
    RESOLVE(smp_no_rendevous_barrier);
    RESOLVE(icc_query_nowait);
    RESOLVE_NOERR(Starsha_UcodeInfo);
    RESOLVE_NOERR(gpu_devid_is_9924);
    RESOLVE_NOERR(gc_get_fw_info);
    RESOLVE_NOERR(eap_hdd_key);
    RESOLVE_NOERR(edid);
    RESOLVE(wlanbt);
    RESOLVE(kern_reboot);
    RESOLVE(set_gpu_freq);
    RESOLVE(set_pstate);
    RESOLVE(update_vddnp);
    RESOLVE(set_cu_power_gate);
    RESOLVE_NOERR(set_nclk_mem_spd);
    RESOLVE_NOERR(pstate_before_shutdown);
    return 1;
}

#define	M_WAITOK 0x0002
#define	M_ZERO   0x0100

#define	VM_MEMATTR_DEFAULT		0x06

#define KERNEL_CONTIG_MAX_ATTEMPTS 3
#define KERNEL_CONTIG_SLOTS 16

struct kernel_contig_record {
    void *alias;
    vm_offset_t original_va;
    vm_paddr_t physical;
    size_t size;
    int in_use;
};

static struct kernel_contig_record kernel_contig_records[KERNEL_CONTIG_SLOTS];
static volatile u32 kernel_contig_lock;

static void kernel_contig_lock_acquire(void)
{
    while (__sync_lock_test_and_set(&kernel_contig_lock, 1))
        __asm__ volatile("pause");
}

static void kernel_contig_lock_release(void)
{
    __sync_lock_release(&kernel_contig_lock);
}

/*
 * kmem_alloc_contig promises a physically contiguous allocation. Verify the
 * mapping page by page before publishing the direct-map alias, so an ABI or
 * allocator mismatch fails closed instead of handing off a fragmented range.
 * The helper checks both the allocator VA and its direct-map alias, including
 * the first page. All range arithmetic is bounded before the walk begins.
 *
 * Sampling step (2026-12-03): one Orbis base page, ORBIS_PAGE_SIZE
 * (16 KiB). The FW14 dump shows pmap_extract masking the base-page
 * offset with 0x3fff, so 16 KiB is the native base-page unit; the
 * previous step (1 << PAGE_SHIFT, 4 KiB) sampled more densely but
 * named the wrong unit, because PAGE_SHIFT is the x86 PTE index shift,
 * not the Orbis page shift. Per-Orbis-page sampling still catches a
 * non-linear mapping at every base-page boundary, including inside
 * 2 MiB / 1 GiB huge-page mappings.
 */
static int kernel_contig_mapping_is_linear(vm_offset_t original_va,
                                           vm_offset_t alias_va,
                                           vm_paddr_t physical,
                                           size_t size)
{
    size_t offset;
    size_t mapping_page_size = (size_t)ORBIS_PAGE_SIZE;

    if (!mapping_page_size ||
        (mapping_page_size & (mapping_page_size - 1)) ||
        !original_va || !alias_va || !physical || !size ||
        original_va > (vm_offset_t)~(vm_offset_t)0 - (size - 1) ||
        alias_va > (vm_offset_t)~(vm_offset_t)0 - (size - 1) ||
        physical > (vm_paddr_t)~(vm_paddr_t)0 - (size - 1))
        return 0;

    for (offset = 0; offset < size; offset += mapping_page_size) {
        vm_paddr_t original_pa;
        vm_paddr_t alias_pa;
        vm_paddr_t expected_pa = physical + offset;

        original_pa = kern.pmap_extract(kern.kernel_pmap_store,
                                        original_va + offset);
        alias_pa = kern.pmap_extract(kern.kernel_pmap_store,
                                     alias_va + offset);
        if (original_pa != expected_pa || alias_pa != expected_pa)
            return 0;
    }

    return 1;
}

void *kernel_alloc_contig_range(size_t size, vm_paddr_t low,
                                vm_paddr_t high_inclusive)
{
    vm_offset_t original_va = 0;
    vm_paddr_t physical = 0;
    vm_paddr_t high_exclusive;
    size_t allocation_size;
    void *alias = NULL;
    int attempt;
    int slot = -1;

    /*
     * The public/internal callers use an inclusive upper byte (E820 and
     * Linux initrd_addr_max semantics). Orbis kmem_alloc_contig expects an
     * exclusive upper bound and rounds allocations to PAGE_SIZE. Validate
     * the complete rounded allocation before converting the bound.
     */
    if (!size || size > (size_t)-1 - PAGE_MASK ||
        high_inclusive == (vm_paddr_t)~(vm_paddr_t)0)
        return NULL;

    allocation_size = (size + PAGE_MASK) & ~(size_t)PAGE_MASK;
    high_exclusive = high_inclusive + 1;

    if (!allocation_size ||
        low < 0x00100000ULL || high_inclusive > 0x7fffffffULL ||
        low >= high_exclusive ||
        (vm_paddr_t)allocation_size > high_exclusive - low ||
        !kern.kmem_alloc_contig || !kern.kmem_free ||
        !kern.pmap_extract || !kern.kernel_map || !kern.kernel_pmap_store)
        return NULL;

    /* A failed allocation must return to the caller, never spin forever. */
    for (attempt = 0; attempt < KERNEL_CONTIG_MAX_ATTEMPTS; attempt++) {
        original_va = kern.kmem_alloc_contig(
            *kern.kernel_map, size, M_ZERO | M_WAITOK,
            low, high_exclusive, PAGE_SIZE, 0, VM_MEMATTR_DEFAULT);
        if (original_va)
            break;
    }

    if (!original_va)
        return NULL;

    if ((original_va & PAGE_MASK) ||
        original_va > (vm_offset_t)~(vm_offset_t)0 - (allocation_size - 1)) {
        kern.kmem_free(*kern.kernel_map, original_va, size);
        return NULL;
    }

    physical = kern.pmap_extract(kern.kernel_pmap_store, original_va);
    if (!physical || physical < low ||
        (physical & PAGE_MASK) ||
        physical > high_exclusive - allocation_size) {
        kern.kmem_free(*kern.kernel_map, original_va, size);
        return NULL;
    }

    alias = (void *)PA_TO_DM(physical);
    if (!alias ||
        !kernel_contig_mapping_is_linear(original_va, (vm_offset_t)alias,
                                         physical, allocation_size)) {
        kern.kmem_free(*kern.kernel_map, original_va, size);
        return NULL;
    }

    kernel_contig_lock_acquire();
    for (int i = 0; i < KERNEL_CONTIG_SLOTS; i++) {
        if (!kernel_contig_records[i].in_use) {
            slot = i;
            kernel_contig_records[i].alias = alias;
            kernel_contig_records[i].original_va = original_va;
            kernel_contig_records[i].physical = physical;
            kernel_contig_records[i].size = size;
            kernel_contig_records[i].in_use = 1;
            break;
        }
    }
    kernel_contig_lock_release();

    if (slot < 0) {
        kern.kmem_free(*kern.kernel_map, original_va, size);
        return NULL;
    }

    return alias;
}

void *kernel_alloc_contig(size_t size)
{
    return kernel_alloc_contig_range(size, 0x00100000ULL, 0x7fffffffULL);
}

int kernel_contig_get_info(void *addr, vm_paddr_t *physical,
                           size_t *size)
{
    int found = 0;

    if (!addr || !physical || !size)
        return 0;

    kernel_contig_lock_acquire();
    for (int i = 0; i < KERNEL_CONTIG_SLOTS; i++) {
        if (kernel_contig_records[i].in_use &&
            kernel_contig_records[i].alias == addr) {
            *physical = kernel_contig_records[i].physical;
            *size = kernel_contig_records[i].size;
            found = 1;
            break;
        }
    }
    kernel_contig_lock_release();
    return found;
}

void kernel_free_contig(void *addr, size_t size)
{
    vm_offset_t original_va = 0;
    size_t recorded_size = 0;
    int found = 0;

    if (!addr)
        return;

    kernel_contig_lock_acquire();
    for (int i = 0; i < KERNEL_CONTIG_SLOTS; i++) {
        if (kernel_contig_records[i].in_use &&
            kernel_contig_records[i].alias == addr) {
            if (kernel_contig_records[i].size == size) {
                original_va = kernel_contig_records[i].original_va;
                recorded_size = kernel_contig_records[i].size;
                kernel_contig_records[i].in_use = 0;
                kernel_contig_records[i].alias = NULL;
                kernel_contig_records[i].original_va = 0;
                kernel_contig_records[i].physical = 0;
                kernel_contig_records[i].size = 0;
                found = 1;
            }
            break;
        }
    }
    kernel_contig_lock_release();

    if (!found) {
        kern.printf("kernel_free_contig: unknown buffer or size mismatch (%p, %zu)\n",
                    addr, size);
        return;
    }

    kern.kmem_free(*kern.kernel_map, original_va, recorded_size);
}

#define KERNEL_HOOK_MAX_SIZE 15
#define KERNEL_HOOK_FW14_ICC_QUERY_GUARD_SIZE 0x140u

int kernel_hook_build_patch_bytes(u8 *patch, size_t capacity,
                                  size_t patch_size, size_t jump_size,
                                  s64 displacement, void *target)
{
    s32 relative;

    if (!patch || !target || !patch_size ||
        patch_size > capacity || patch_size > KERNEL_HOOK_MAX_SIZE ||
        (jump_size != 5u && jump_size != 14u) ||
        patch_size < jump_size)
        return 0;

    if (jump_size == 5u &&
        (displacement < -0x80000000LL || displacement > 0x7fffffffLL))
        return 0;

    memset(patch, 0x90, patch_size);

    if (jump_size == 14u) {
        patch[0] = 0xff;
        patch[1] = 0x25;
        memset(&patch[2], 0, 4);
        memcpy(&patch[6], &target, sizeof(target));
    } else {
        relative = (s32)displacement;
        patch[0] = 0xe9;
        memcpy(&patch[1], &relative, sizeof(relative));
    }

    return 1;
}

/* NOTE 2026-12-04 (owner decision): SMP patch context now compiled for all firmwares, including FW14.00. Former guard: #if !defined(PS4_14_00) || defined(ENABLE_EXPERIMENTAL_FW14_HOOK) */
struct kernel_hook_patch_context {
    void *site;
    const u8 *expected;
    const u8 *bytes;
    size_t size;
    u32 writer_cpu;
    volatile int claimed;
    volatile int conflict;
    volatile int written;
};

static void kernel_hook_patch_action(void *arg)
{
    struct kernel_hook_patch_context *context = arg;

    if (cpu_apic_id() != context->writer_cpu ||
        !__sync_bool_compare_and_swap(&context->claimed, 0, 1))
        return;

    /*
     * Recheck the bytes on the selected writer CPU inside rendezvous.
     * The caller-side check alone has a TOCTOU window: another kernel
     * component could change the site before this CPU reaches the action.
     */
    if (memcmp(context->site, context->expected, context->size) != 0) {
        __sync_lock_test_and_set(&context->conflict, 1);
        return;
    }

    {
        u64 wp = write_protect_disable();
        memcpy(context->site, context->bytes, context->size);
        write_protect_restore(wp);
    }
    __sync_synchronize();
    __sync_lock_test_and_set(&context->written, 1);
}

/*
 * Teardown flush, runs on every CPU after the patch-action barrier:
 * invalidate the patched pages on this CPU (INVLPG per Orbis page),
 * reload CR3 (non-global TLB flush), then WBINVD for cache coherency.
 * WBINVD alone does not invalidate TLB entries, and a BSP-only CR3
 * reload would leave stale entries on the other CPUs.
 */
static void kernel_hook_patch_flush(void *arg)
{
    struct kernel_hook_patch_context *context = arg;

    if (context && context->site && context->size) {
        uintptr_t start =
            (uintptr_t)context->site & ~(uintptr_t)ORBIS_PAGE_MASK;
        uintptr_t end =
            ((uintptr_t)context->site + context->size +
             ORBIS_PAGE_MASK) & ~(uintptr_t)ORBIS_PAGE_MASK;
        if (end > start) {
            uintptr_t va;
            for (va = start; va < end; va += ORBIS_PAGE_SIZE)
                invlpg((void *)va);
        }
    }
    tlb_flush_local();
    wbinvd();
}

static int __attribute__((unused)) kernel_hook_patch_smp(void *site, const u8 *expected,
                                 const u8 *bytes, size_t size)
{
    struct kernel_hook_patch_context context;

    if (!kern.smp_rendezvous || !kern.smp_no_rendevous_barrier ||
        !site || !expected || !bytes || !size ||
        size > KERNEL_HOOK_MAX_SIZE)
        return 0;

    if (!kern.sched_pin || !kern.sched_unpin)
        return 0;

    /* Keep the caller CPU stable while its APIC ID selects the patch writer. */
    kern.sched_pin();
    context.site = site;
    context.expected = expected;
    context.bytes = bytes;
    context.size = size;
    context.writer_cpu = cpu_apic_id();
    if (context.writer_cpu > 0xffu) {
        kern.sched_unpin();
        return 0;
    }
    context.claimed = 0;
    context.conflict = 0;
    context.written = 0;

    /*
     * NULL keeps the rendezvous barriers enabled. The no-rendezvous-barrier
     * sentinel would let CPUs enter the patch action at different times.
     */
    kern.smp_rendezvous(NULL, kernel_hook_patch_action,
                        kernel_hook_patch_flush, &context);
    __sync_synchronize();
    kern.sched_unpin();
    return context.written && !context.conflict;
}

static volatile int kernel_hook_lock;
static int kernel_hook_active;
static u8 *kernel_hook_site;
static size_t kernel_hook_size;
static u8 kernel_hook_original[KERNEL_HOOK_MAX_SIZE];
static u8 kernel_hook_installed[KERNEL_HOOK_MAX_SIZE];

int kernel_hook_install_with_commit(void *target, void *patch_site,
                                    kernel_hook_commit_fn commit,
                                    void *commit_arg)
{
/* NOTE 2026-12-04 (owner decision): FW14.00 fail-closed gate removed at the owner's explicit request, after the risks were explained (rendezvous without timeout, no safe rollback after SHUTTING_DOWN, kernel_map without runtime proof, thread+0x3fc provisional, TLB teardown FreeBSD semantics unproven on Orbis, UFS2 write). Risks remain: see FASE_REMOCAO_TRAVAS_FW1400_20261204.md. */
#if defined(PS4_14_00)
    /*
     * The 0x140-byte RIP guard is derived specifically from the FW14
     * icc_query_nowait function. Never reuse it for an unrelated patch site.
     */
    if (!kern.icc_query_nowait || patch_site != kern.icc_query_nowait) {
        if (kern.printf)
            kern.printf("kernel_hook_install: refusing non-ICC FW14 patch site");
        return 0;
    }

    /* FW14 installs must publish ARMED inside the rendezvous commit. */
    if (!commit) {
        if (kern.printf)
            kern.printf("kernel_hook_install: FW14 requires an atomic commit callback");
        return 0;
    }
#endif
    uintptr_t target_address = (uintptr_t)target;
    uintptr_t site_address = (uintptr_t)patch_site;
    s64 displacement;
    size_t jump_size;
    u8 patch[KERNEL_HOOK_MAX_SIZE] = {0};
    size_t patch_size;

    if (!target || !patch_site || target == patch_site ||
        (target_address >> 48) != 0xffffULL ||
        (site_address >> 48) != 0xffffULL ||
        !kern.smp_rendezvous || !kern.smp_no_rendevous_barrier)
        return 0;

    if (__sync_lock_test_and_set(&kernel_hook_lock, 1))
        return 0;

    if (kernel_hook_active) {
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }

    displacement = (s64)target_address - (s64)(site_address + 5);
    jump_size = (displacement < -0x80000000LL ||
                 displacement > 0x7fffffffLL) ? 14u : 5u;

    /*
     * The detour bytes are padded to a whole-instruction span. For the FW14
     * icc_query_nowait entry this is 6 bytes for rel32 and 15 for abs64.
     * The callback emulates the original non-shutdown return path, so no
     * trampoline or displaced-instruction execution is required.
     * The same span is nevertheless validated as relocatable above
     * (x86_span_relocatable), so a future trampoline execution path
     * would start from a span already proven relocatable; no
     * executable trampoline is reserved by this install path.
     */
    if (!x86_decode_patch_span((const u8 *)patch_site, 64,
                               jump_size, KERNEL_HOOK_MAX_SIZE,
                               &patch_size)) {
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }

#if defined(PS4_14_00)
    /*
     * FW14 integration (staging): prove the stolen span can be relocated
     * to a trampoline before patching. The candidate trampoline VA is
     * site + 2 MiB, the same conventional displacement used by the
     * dump-analyzer simulation; it is a VALIDATION address only -- no
     * executable trampoline memory is reserved here and the installed
     * FW14 ICC hook still uses the emulated-return detour, not a
     * trampoline execution path. If any stolen instruction cannot be
     * relocated (internal branch into the span, out-of-range rel8),
     * refuse the install instead of patching unrelocatable code.
     */
    if (!x86_span_relocatable((const u8 *)patch_site, 64, site_address,
                              site_address + 0x200000ULL, patch_size)) {
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }
#endif

    if (!kernel_hook_build_patch_bytes(patch, sizeof(patch), patch_size,
                                       jump_size, displacement, target)) {
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }
    if (jump_size == 14u)
        kern.printf("kernel_hook_install: using absolute jump");
    else
        kern.printf("kernel_hook_install: using relative jump");

    memcpy(kernel_hook_original, patch_site, patch_size);
    memcpy(kernel_hook_installed, patch, patch_size);
    kernel_hook_site = patch_site;
    kernel_hook_size = patch_size;
    kernel_hook_active = 1;

#if defined(PS4_14_00)
    if (!kernel_hook_rendezvous_patch(patch_site, kernel_hook_original,
                                      patch, patch_size,
                                      KERNEL_HOOK_FW14_ICC_QUERY_GUARD_SIZE,
                                      commit, commit_arg)) {
#else
    if (!kernel_hook_patch_smp(patch_site, kernel_hook_original,
                               patch, patch_size) ||
        (commit && !commit(commit_arg))) {
#endif
        kernel_hook_active = 0;
        kernel_hook_site = NULL;
        kernel_hook_size = 0;
        memset(kernel_hook_original, 0, sizeof(kernel_hook_original));
        memset(kernel_hook_installed, 0, sizeof(kernel_hook_installed));
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }

    __sync_lock_release(&kernel_hook_lock);
    return 1;
}

int kernel_hook_install(void *target, void *patch_site)
{
    return kernel_hook_install_with_commit(target, patch_site, NULL, NULL);
}

int kernel_hook_remove(void)
{
/* NOTE 2026-12-04 (owner decision): FW14.00 fail-closed gate removed at the owner's explicit request, after the risks were explained (rendezvous without timeout, no safe rollback after SHUTTING_DOWN, kernel_map without runtime proof, thread+0x3fc provisional, TLB teardown FreeBSD semantics unproven on Orbis, UFS2 write). Risks remain: see FASE_REMOCAO_TRAVAS_FW1400_20261204.md. */
    if (__sync_lock_test_and_set(&kernel_hook_lock, 1))
        return 0;

    if (!kernel_hook_active) {
        __sync_lock_release(&kernel_hook_lock);
        return 1;
    }

    /*
     * Never overwrite a site that another component changed after install.
     * Keep the original/installed snapshots alive if verification fails.
     */
    if (!kernel_hook_site || !kernel_hook_size ||
        kernel_hook_size > sizeof(kernel_hook_original) ||
        ((uintptr_t)kernel_hook_site >> 48) != 0xffffULL ||
        memcmp(kernel_hook_site, kernel_hook_installed,
               kernel_hook_size) != 0) {
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }

#if defined(PS4_14_00)
    if (!kernel_hook_rendezvous_patch(kernel_hook_site, kernel_hook_installed,
                                      kernel_hook_original, kernel_hook_size,
                                      KERNEL_HOOK_FW14_ICC_QUERY_GUARD_SIZE,
                                      NULL, NULL)) {
#else
    if (!kernel_hook_patch_smp(kernel_hook_site, kernel_hook_installed,
                               kernel_hook_original, kernel_hook_size)) {
#endif
        __sync_lock_release(&kernel_hook_lock);
        return 0;
    }

    kernel_hook_active = 0;
    kernel_hook_site = NULL;
    kernel_hook_size = 0;
    memset(kernel_hook_original, 0, sizeof(kernel_hook_original));
    memset(kernel_hook_installed, 0, sizeof(kernel_hook_installed));
    __sync_lock_release(&kernel_hook_lock);
    return 1;
}

void kernel_syscall_install(int num, void *call, int narg)
{
    struct sysent_t *sy = &kern.sysent[num];

    kern.sched_pin();
    u64 wp = write_protect_disable();

    memset(sy, 0, sizeof(*sy));
    sy->sy_narg = narg;
    sy->sy_call = call;
    sy->sy_thrcnt = 1;

    write_protect_restore(wp);
    kern.sched_unpin();
}

void kernel_remap(void *start, void *end, int perm)
{
    u64 s = ((u64)start) & ~(u64)(PAGE_SIZE-1);
    u64 e = ((u64)end + PAGE_SIZE - 1) & ~(u64)(PAGE_SIZE-1);

    kern.printf("pmap_protect(pmap, %p, %p, %d)\n", (void*)s, (void*)e, perm);
    kern.pmap_protect(kern.kernel_pmap_store, s, e, perm);
}

static volatile int _global_test = 0;

#ifndef DO_NOT_REMAP_RWX
extern u8 _start[], _end[];

static int patch_pmap_check(void)
{
    u8 *p;

    for (p = (u8*)kern.pmap_protect;
         p < ((u8*)kern.pmap_protect + 0x500); p++) {
        #ifdef PS4_6_72
        if (!memcmp(p, "\xF8\xF7\xD0\x83\xE0\x06", 6)) { // bytes were slightly different on 6.72
            p[5] = 0;
            kern.printf("pmap_protect patch successful (found at %p)\n", p);
            return 1;
        }
        /*#ifdef PS4_5_05
        if (!memcmp(p, "\xB8\x06\x00\x00\x00\xC4", 6)) {
            p[1] = 0;
            kern.printf("pmap_protect patch successful (found at %p)\n", p);
            return 1;
        }*/
        #else
        if (!memcmp(p, "x83\xe0\x06\x83\xf8\x06", 6)) {
            p[2] = 0;
            kern.printf("pmap_protect patch successful (found at %p)\n", p);
            return 1;
        }
        #endif
    }
    kern.printf("pmap_protect patch failed!\n");
    return 0;
}
#endif

int kernel_init(void *_early_printf)
{
    int rv = -1;

    if (_early_printf)
        early_printf = _early_printf;

    eprintf("kernel_init()\n");

#ifdef KASLR
    // use `early_printf` to calculate kernel base
    if (early_printf == NULL)
        return -1;

    kern.kern_base = (u64)(early_printf - kern_off_printf);
    if ((kern.kern_base & PAGE_MASK) != 0) {
        eprintf("Kernel base is not aligned\n");
        return -1;
    } else {
        eprintf("Kernel base = %llx\n", kern.kern_base);
    }

    u64 DMPML4I = *(u32 *)(kern.kern_base + kern_off_dmpml4i);
    u64 DMPDPI = *(u32 *)(kern.kern_base + kern_off_dmpdpi);

#else
    kern.kern_base = KVADDR(0x1ff, 0x1fe, 0, 0); // 0xffffffff80000000

    u64 DMPML4I = 0x1fc;
    u64 DMPDPI = 0;
#endif

    /*
     * The transition PML4 preserves the kernel's existing Direct Map entry.
     * Loader physical accesses stay below 4 GiB, so the selected PDP index
     * must leave four 1-GiB slots without crossing the PML4 boundary.
     */
    if (DMPML4I < 256 || DMPML4I > 511 || DMPDPI > 508) {
        eprintf("Unsupported direct-map indices: PML4=%llu PDP=%llu\n",
                (unsigned long long)DMPML4I,
                (unsigned long long)DMPDPI);
        return -1;
    }

    if (!cpu_has_1g_pages()) {
        eprintf("CPU does not advertise 1-GiB page support required by kexec\n");
        return -1;
    }

    kern.dmap_base = KVADDR(DMPML4I, DMPDPI, 0, 0);
    eprintf("Direct map base = %llx\n", kern.dmap_base);

    // We may not be mapped writable yet, so to be able to write to globals
    // we need WP disabled.
    u64 flags = intr_disable();
    u64 wp = write_protect_disable();

#ifndef NO_SYMTAB
    Elf64_Ehdr *ehdr = find_kern_ehdr();
    if (!ehdr) {
        eprintf("Could not find kernel ELF header\n");
        goto err;
    }
    eprintf("ELF header at %p\n", ehdr);

    Elf64_Dyn *dyn = elf_get_dyn(ehdr);
    if (!dyn) {
        eprintf("Could not find kernel dynamic header\n");
        goto err;
    }
    eprintf("ELF dynamic section at %p\n", dyn);

    if (!elf_parse_dyn(dyn)) {
        eprintf("Failed to parse ELF dynamic section\n");
        goto err;
    }
#endif

    if (!resolve_symbols()) {
        eprintf("Failed to resolve all symbols\n");
        goto err;
    }

    // Pin ourselves as soon as possible. This is expected to be released by the caller.
    kern.sched_pin();

#ifndef DO_NOT_REMAP_RWX
    if (!patch_pmap_check())
        goto err;
#endif

#ifndef DO_NOT_REMAP_RWX
    // kernel_remap may need interrupts, but may not write to globals!
    enable_interrupts();
    kernel_remap(_start, _end, 7);
    disable_interrupts();
#endif

    // Writing to globals is now safe.

    kern.printf("Testing global variable access (write protection)...\n");
    _global_test = 1;
    kern.printf("OK.\n");

    kern.printf("Kernel interface initialized\n");
    rv = 0;

err:
    write_protect_restore(wp);
    intr_restore(flags);
    return rv;
}
