// Incluido por r36s_layer.cpp, fora do namespace anonimo.
namespace amostra {
constexpr uint32_t kCasas = 1u << 14;
std::atomic<uintptr_t> g_onde[kCasas];
std::atomic<uint32_t> g_vezes[kCasas], g_total;
// Sem trava e sem memoria nova: roda dentro de um sinal.
void Marca(uintptr_t pc) {
  pc >>= 6;
  uint32_t h = static_cast<uint32_t>((pc * 0x9E3779B97F4A7C15ull) >> 50);
  for (int i = 0; i < 64; ++i, h = (h + 1) & (kCasas - 1)) {
    uintptr_t v = g_onde[h].load(std::memory_order_relaxed);
    if (!v && g_onde[h].compare_exchange_strong(v, pc)) v = pc;
    if (v == pc) {
      g_vezes[h].fetch_add(1, std::memory_order_relaxed);
      break;
    }
  }
  g_total.fetch_add(1, std::memory_order_relaxed);
}
void Escreve(FILE* f, int t) {
  struct Linha { std::string modulo; uintptr_t desvio; uint32_t n; };
  std::vector<Linha> v;
  std::map<std::string, uint32_t> soma;
  for (uint32_t i = 0; i < kCasas; ++i) {
    const uint32_t n = g_vezes[i].exchange(0);
    if (!n) continue;
    const uintptr_t pc = g_onde[i].load() << 6;
    Linha l = {"?", pc, n};
    char nome[512] = {};
#if defined(_WIN32)
    HMODULE m = nullptr;
    if (GetModuleHandleExA(6, reinterpret_cast<const char*>(pc + 63), &m) && m) {
      GetModuleFileNameA(m, nome, sizeof(nome) - 1);
      l.desvio = pc - reinterpret_cast<uintptr_t>(m);
    }
#elif defined(__linux__)
    Dl_info d = {};
    if (dladdr(reinterpret_cast<void*>(pc + 63), &d) && d.dli_fname) {
      std::snprintf(nome, sizeof nome, "%s", d.dli_fname);
      l.desvio = pc - reinterpret_cast<uintptr_t>(d.dli_fbase);
    }
#endif
    if (*nome) {
      l.modulo = nome;
      l.modulo = l.modulo.substr(l.modulo.find_last_of("/\\") + 1);
    }
    soma[l.modulo] += n;
    v.push_back(std::move(l));
  }
  std::fprintf(f, "== %d s, %u amostras\n", t, g_total.exchange(0));
  for (const auto& [m, n] : soma) std::fprintf(f, "M %s %u\n", m.c_str(), n);
  std::sort(v.begin(), v.end(), [](const Linha& a, const Linha& b) { return a.n > b.n; });
  if (v.size() > 300) v.resize(300);
  for (const Linha& l : v) {
    std::fprintf(f, "%s %llx %u\n", l.modulo.c_str(), static_cast<unsigned long long>(l.desvio), l.n);
  }
#if defined(__linux__)
  // Tempo de processador de cada thread, em centesimos de segundo desde o comeco.
  if (DIR* d = opendir("/proc/self/task")) {
    while (dirent* e = readdir(d)) {
      const std::string c = std::string("/proc/self/task/") + e->d_name + "/stat";
      FILE* a = std::fopen(c.c_str(), "r");
      if (!a) continue;
      char b[512] = {};
      std::fread(b, 1, sizeof(b) - 1, a);
      std::fclose(a);
      const char* p = std::strrchr(b, ')');
      const char* q = std::strchr(b, '(');
      unsigned long u = 0, s = 0;
      if (p && q && std::sscanf(p + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &u, &s) == 2 &&
          u + s > 100) {
        std::fprintf(f, "T %s %.*s %lu %lu\n", e->d_name, static_cast<int>(p - q - 1), q + 1, u, s);
      }
    }
    closedir(d);
  }
#endif
  std::fflush(f);
}
}  // namespace amostra

void ComecaAmostra() {
  static bool feito = false;
  if (feito) return;
  feito = true;
  const char* arq = std::getenv("SP_AMOSTRA");
  FILE* f = arq ? std::fopen(arq, "w") : nullptr;
  if (!f) return;
#if defined(_WIN32)
  HANDLE alvo = nullptr;
  DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &alvo, 0, FALSE,
                  DUPLICATE_SAME_ACCESS);
  std::thread([alvo] {
    for (;;) {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
      CONTEXT c = {};
      c.ContextFlags = CONTEXT_CONTROL;
      if (SuspendThread(alvo) == DWORD(-1)) return;
      const bool ok = GetThreadContext(alvo, &c);
      ResumeThread(alvo);
      if (ok) amostra::Marca(c.Rip);
    }
  }).detach();
#elif defined(__linux__)
  struct sigaction a = {};
  a.sa_flags = SA_SIGINFO | SA_RESTART;
  a.sa_sigaction = [](int, siginfo_t*, void* u) {
    amostra::Marca(static_cast<ucontext_t*>(u)->uc_mcontext.pc);
  };
  sigaction(SIGPROF, &a, nullptr);
  sigset_t so;
  sigemptyset(&so);
  sigaddset(&so, SIGPROF);
  pthread_sigmask(SIG_UNBLOCK, &so, nullptr);
  sigevent e = {};
  e.sigev_notify = SIGEV_THREAD_ID;
  e.sigev_signo = SIGPROF;
  e._sigev_un._tid = static_cast<int>(syscall(SYS_gettid));
  timer_t t;
  if (timer_create(CLOCK_THREAD_CPUTIME_ID, &e, &t)) {
    Say("amostra: timer_create falhou, %d", errno);
    std::fclose(f);
    return;
  }
  itimerspec i = {{0, 10000000}, {0, 10000000}};
  timer_settime(t, 0, &i, nullptr);
#endif
  Fixa();
  Say("amostra ligada");
  std::thread([f] {
    for (int t = 20;; t += 20) {
      std::this_thread::sleep_for(std::chrono::seconds(20));
      amostra::Escreve(f, t);
    }
  }).detach();
}