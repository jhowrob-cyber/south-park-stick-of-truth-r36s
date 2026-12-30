/* Behaves like FFmpeg: 320 aligned blocks, cleared with memset, a few used, all freed. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void* (*volatile zera)(void*, int, size_t) = memset;
static const size_t T = 460u * 1024 + 72;

static long rss(void) {
  long a = 0, b = 0;
  FILE* f = fopen("/proc/self/statm", "r");
  if (f) {
    if (fscanf(f, "%ld %ld", &a, &b) != 2) b = 0;
    fclose(f);
  }
  return b * 4 / 1024;
}

static int soma(const unsigned char* p, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (p[i]) return 1;
  return 0;
}

static void* fio(void* x) {
  int erro = 0;
  for (int i = 0; i < 300; ++i) {
    unsigned char* p;
    if (posix_memalign((void**)&p, 32, T)) return (void*)1;
    if (i & 1) p[i] = 7, p[T - 1] = 9;
    zera(p, 0, T);
    erro |= soma(p, T);
    zera(p, 0x5a, T);
    if (p[0] != 0x5a || p[T / 2] != 0x5a || p[T - 1] != 0x5a) erro |= 2;
    zera(p, 0, T);
    erro |= soma(p, T);
    free(p);
  }
  return (void*)(long)erro;
}

int main(void) {
  unsigned char* v[320];
  int erro = 0;
  const long antes = rss();
  for (int i = 0; i < 320; ++i) {
    if (posix_memalign((void**)&v[i], 32, T)) return 1;
    zera(v[i], 0, T);
  }
  const long depois = rss();
  for (int i = 0; i < 320; i += 20) {
    erro |= soma(v[i], T);
    zera(v[i], 0xff, T);
    if (v[i][T - 1] != 0xff) erro |= 4;
  }
  erro |= soma(v[1], T);
  for (int i = 0; i < 320; ++i) free(v[i]);
  pthread_t t[4];
  for (int i = 0; i < 4; ++i) pthread_create(&t[i], 0, fio, 0);
  for (int i = 0; i < 4; ++i) {
    void* r;
    pthread_join(t[i], &r);
    erro |= (int)(long)r;
  }
  printf("RAM antes %ld MB, com 320 blocos %ld MB, erro %d\n", antes, depois, erro);
  return erro;
}
