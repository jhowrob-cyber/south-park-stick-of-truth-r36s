/*
 * alivio - R36S memory relief, loaded with ld.so --preload.
 *
 * The engine opens 320 XMA (audio) decoders at startup. FFmpeg allocates about 460 KB for each one
 * with posix_memalign and clears it with memset, which makes every page resident although almost no
 * decoder is ever used. Here the clear of such a block drops the pages instead: private anonymous
 * memory reads back as zeros and only costs RAM once a decoder really writes to it.
 *
 * Only the block the same thread has just received from posix_memalign is treated this way, so the
 * memory is always private heap memory. Every other call goes to the C library unchanged.
 *
 * by jhowrob and Claude
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <unistd.h>

#define GRANDE ((size_t)256 * 1024)

typedef void* (*memset_t)(void*, int, size_t);
typedef int (*memalign_t)(void**, size_t, size_t);

static memset_t memset_real;
static memalign_t memalign_real;
static size_t pagina;
static unsigned long poupado;
static unsigned blocos;

static __thread char* ultimo __attribute__((tls_model("initial-exec")));
static __thread size_t ultimo_tamanho __attribute__((tls_model("initial-exec")));

static void* memset_simples(void* destino, int valor, size_t n) {
  volatile unsigned char* p = destino;
  while (n--) {
    *p++ = (unsigned char)valor;
  }
  return destino;
}

__attribute__((constructor)) static void inicia(void) {
  pagina = (size_t)sysconf(_SC_PAGESIZE);
  prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY, 0, 0, 0); /* lets raiox look at the threads */
  memalign_real = (memalign_t)dlsym(RTLD_NEXT, "posix_memalign");
  memset_real = (memset_t)dlsym(RTLD_NEXT, "memset");
}

__attribute__((destructor)) static void termina(void) {
  fprintf(stderr, "[alivio] %u blocos, %lu MB poupados\n", blocos, poupado >> 20);
}

__attribute__((visibility("default"))) int posix_memalign(void** saida, size_t alinhamento,
                                                          size_t n) {
  if (!memalign_real) {
    memalign_real = (memalign_t)dlsym(RTLD_NEXT, "posix_memalign");
    if (!memalign_real) {
      return ENOMEM;
    }
  }
  const int erro = memalign_real(saida, alinhamento, n);
  if (n >= GRANDE) {
    ultimo = erro ? NULL : *saida;
    ultimo_tamanho = n;
  }
  return erro;
}

__attribute__((visibility("default"))) void* memset(void* destino, int valor, size_t n) {
  if (!memset_real) {
    return memset_simples(destino, valor, n);
  }
  if (__builtin_expect(n >= GRANDE && valor == 0 && destino == (void*)ultimo &&
                           n <= ultimo_tamanho && pagina,
                       0)) {
    char* inicio = destino;
    char* fim = inicio + n;
    char* a = (char*)(((uintptr_t)inicio + pagina - 1) & ~(uintptr_t)(pagina - 1));
    char* b = (char*)((uintptr_t)fim & ~(uintptr_t)(pagina - 1));
    ultimo = NULL;
    if (madvise(a, (size_t)(b - a), MADV_DONTNEED) == 0) {
      memset_real(inicio, 0, (size_t)(a - inicio));
      memset_real(b, 0, (size_t)(fim - b));
      __atomic_fetch_add(&poupado, (unsigned long)(b - a), __ATOMIC_RELAXED);
      const unsigned k = __atomic_add_fetch(&blocos, 1, __ATOMIC_RELAXED);
      if (k == 1 || k == 320) {
        fprintf(stderr, "[alivio] bloco %u de %zu KB, sem ocupar RAM\n", k, n >> 10);
      }
      return destino;
    }
  }
  return memset_real(destino, valor, n);
}
