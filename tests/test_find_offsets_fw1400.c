/* Teste direto: find_offsets_by_fw() REAL de main-aio.c (staging, com 1400)
 * contra a fw_table REAL de fw_offsets.h v25.2 (staging).
 * main-aio.c e incluido no mesmo TU; main() do payload e renomeado para
 * nao colidir com o main() do teste. Funcoes nao referenciadas sao
 * descartadas por --gc-sections, entao simbolos do payload (get_firmware,
 * read_file, alert, ...) nao precisam de stubs.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define main payload_main_unused
#include "main-aio.c"
#undef main
#include "fw_detect.c"

static int fails = 0;
#define CHECK(cond, ...) do { \
  if (cond) { printf("PASS: "); printf(__VA_ARGS__); printf("\n"); } \
  else { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } \
} while (0)

int main(void) {
  fw_offsets_t *e;
  e = find_offsets_by_fw(1400);
  CHECK(e != 0, "find_offsets_by_fw(1400) != NULL (antes: NULL -> -120)");
  if (e) {
    CHECK(e->fw_ver == 1400, "fw_ver == 1400 (got %u)", e->fw_ver);
    CHECK(e->xfast_syscall == 0x1c0, "xfast_syscall == 0x1c0");
    CHECK(e->printf_off == 0x2E07C0, "printf == 0x2E07C0");
    CHECK(e->kmem_alloc == 0x466540, "kmem_alloc == 0x466540");
    CHECK(e->kernel_map == 0x22D1D50, "kernel_map == 0x22D1D50");
    CHECK(e->patch1 == 0x46660C, "patch1 == 0x46660C");
    CHECK(e->patch2 == 0x466614, "patch2 == 0x466614");
    CHECK(e->pstate == 0x3A2E40, "pstate == 0x3A2E40");
  }
  e = find_offsets_by_fw(1352);
  CHECK(e != 0 && e->fw_ver == 1352, "find_offsets_by_fw(1352) regressao OK");
  e = find_offsets_by_fw(505);
  CHECK(e != 0 && e->fw_ver == 505, "find_offsets_by_fw(505) regressao OK");
  e = find_offsets_by_fw(1402);
  CHECK(e == 0, "find_offsets_by_fw(1402) == NULL (fail-closed, sem entrada)");
  e = find_offsets_by_fw(9999);
  CHECK(e == 0, "find_offsets_by_fw(9999) == NULL (desconhecido)");
  {
    char *s = 0, *en = 0;
    get_kexec_blob(1400, &s, &en);
    CHECK(s != 0 && en != 0 && (en - s) == 15240, "get_kexec_blob(1400) == 15240 bytes (blob producao GCC)");
    get_kexec_blob(1352, &s, &en);
    CHECK(s != 0 && en != 0 && (en - s) == 14952, "get_kexec_blob(1352) == 14952 bytes (blob original)");
  }
  printf(fails ? "RESULT: %d FAILURES\n" : "RESULT: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
