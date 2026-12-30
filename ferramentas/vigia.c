/* vigia for the R36S: vigia pid seconds-to-release seconds-to-finish. by jhowrob and Claude */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>
#include "vigia.h"

static pid_t alvo;
static uint64_t base;

static int vigia_le(uint32_t a, uint32_t* v) {
  uint32_t x;
  struct iovec l = {&x, 4}, r = {(void*)(uintptr_t)(base + a), 4};
  if (process_vm_readv(alvo, &l, 1, &r, 1, 0) != 4) return 0;
  *v = __builtin_bswap32(x);
  return 1;
}

static int vigia_poe(uint32_t a, uint32_t v) {
  uint32_t x = __builtin_bswap32(v);
  struct iovec l = {&x, 4}, r = {(void*)(uintptr_t)(base + a), 4};
  const int ok = process_vm_writev(alvo, &l, 1, &r, 1, 0) == 4;
  printf("[vigia] escrita em %08x = %u: %s\n", a, v, ok ? "ok" : strerror(errno));
  fflush(stdout);
  return ok;
}

static void vigia_diz(const char* f, ...) {
  va_list l;
  va_start(l, f);
  vprintf(f, l);
  va_end(l);
  fflush(stdout);
}

static double agora_s(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(int c, char** v) {
  if (c < 4) return 2;
  alvo = (pid_t)atoi(v[1]);
  if (alvo <= 1) return 2;
  const double t1 = atof(v[2]), t2 = atof(v[3]), t0 = agora_s();
  vigia_t w = {0};
  int avisou = 0;
  while (kill(alvo, 0) == 0) {
    const double t = agora_s() - t0;
    for (int k = 32; !base && k < 40; k++) {
      uint32_t x = 0;
      base = 1ull << k;
      if (vigia_le(V_UM, &x) && x == 0x3f800000u) {
        vigia_diz("[vigia] %.1f memoria do jogo em %llx\n", t, (unsigned long long)base);
      } else {
        base = 0;
      }
    }
    if (!base) {
      if (t > 60 && !avisou) {
        avisou = 1;
        vigia_diz("[vigia] nao achei a memoria do jogo: %s\n", strerror(errno));
      }
      sleep(1);
      continue;
    }
    vigia_passo(&w, t, t1, t2);
    usleep(100000);
  }
  vigia_diz("[vigia] fim\n");
  return 0;
}