#pragma once
// SP_TEMPOS=1: onde vai o tempo da thread de video, sem sinais. So ela usa isto.
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#if defined(__linux__)
#include <sys/resource.h>
#include <time.h>
#elif defined(_WIN32)
#include <intrin.h>
#endif

namespace rex::gpu::r36s {

enum class Fase : uint32_t {
  kResto, kDesenho, kTexturas, kAlvos, kPipeline, kEstado, kListas, kMemoria,
  kCopia, kGrava, kEnvia, kEspera, kMostra, kParada, kTotal
};

struct Tempos {
  static constexpr uint32_t kN = uint32_t(Fase::kTotal);
  const bool ligado = std::getenv("SP_TEMPOS") != nullptr;
  Fase agora = Fase::kResto;
  uint64_t desde = Conta(), soma[kN] = {}, vezes[kN] = {}, inicio = desde;
  uint32_t quadros = 0;

  static uint64_t Conta() {
#if defined(__aarch64__)
    uint64_t v;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(v));
    return v;
#else
    return __rdtsc();
#endif
  }
  static uint64_t PorSegundo() {
#if defined(__aarch64__)
    uint64_t v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
#else
    return uint64_t(std::getenv("SP_TSC") ? std::atof(std::getenv("SP_TSC")) : 3.0e9);
#endif
  }
  Fase Troca(Fase f) {
    const uint64_t t = Conta();
    soma[uint32_t(agora)] += t - desde;
    desde = t;
    const Fase antes = agora;
    agora = f;
    return antes;
  }
  void Quadro() {
    if (!ligado) return;
    ++quadros;
    const uint64_t t = Conta(), s = PorSegundo();
    if (t - inicio < 10 * s) return;
    Troca(agora);
    static const char* const nome[kN] = {"resto",  "desenho", "texturas", "alvos", "pipeline",
                                         "estado", "listas",  "memoria",  "copia", "grava",
                                         "envia",  "espera",  "mostra",   "parada"};
    char l[700];
    int n = std::snprintf(l, sizeof l, "[r36s] tempos %u quadros, ms por quadro %.1f:", quadros,
                          double(t - inicio) * 1000 / s / quadros);
    for (uint32_t i = 0; i < kN && n < int(sizeof l) - 60; ++i) {
      n += std::snprintf(l + n, sizeof l - n, " %s %.1f/%u", nome[i],
                         double(soma[i]) * 1000 / s / quadros, unsigned(vezes[i] / quadros));
      soma[i] = vezes[i] = 0;
    }
#if defined(__linux__)
    static rusage a = {};
    rusage r = {};
    getrusage(RUSAGE_THREAD, &r);
    const auto ms = [this](const timeval& x, const timeval& y) {
      return ((x.tv_sec - y.tv_sec) * 1000.0 + (x.tv_usec - y.tv_usec) / 1000.0) / quadros;
    };
    std::snprintf(l + n, sizeof l - n, "; processador %.1f sistema %.1f, cedeu %ld tomaram %ld, faltas %ld",
                  ms(r.ru_utime, a.ru_utime), ms(r.ru_stime, a.ru_stime),
                  (r.ru_nvcsw - a.ru_nvcsw) / long(quadros),
                  (r.ru_nivcsw - a.ru_nivcsw) / long(quadros),
                  (r.ru_minflt - a.ru_minflt) / long(quadros));
    a = r;
#endif
    std::puts(l);
    std::fflush(stdout);
    quadros = 0;
    inicio = desde = Conta();
  }
};

inline Tempos& OsTempos() {
  static Tempos t;
  return t;
}

class Mede {
 public:
  explicit Mede(Fase f) : t_(OsTempos()) {
    if (t_.ligado) {
      antes_ = t_.Troca(f);
      ++t_.vezes[uint32_t(f)];
    }
  }
  ~Mede() {
    if (t_.ligado) t_.Troca(antes_);
  }
  Mede(const Mede&) = delete;
  void Vira(Fase f) {
    if (t_.ligado) t_.Troca(f);
  }

 private:
  Tempos& t_;
  Fase antes_ = Fase::kResto;
};

}  // namespace rex::gpu::r36s