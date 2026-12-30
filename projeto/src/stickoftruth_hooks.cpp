// stickoftruth - ganchos do projeto

#include <rex/ppc/hook.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

// sub_8230C210(us) e a pausa do jogo. Ela divide por 1000 e a renderizacao pede 40 us, entao a
// pausa vira zero e o laco ocupa um nucleo inteiro. SP_PAUSA_US da um tempo minimo a essa pausa.
REX_EXTERN(__imp__sub_8230C210);
REX_HOOK_RAW(sub_8230C210) {
  static const long pausa_us = [] {
    const char* v = std::getenv("SP_PAUSA_US");
    return v ? std::atol(v) : 0L;
  }();
  if (pausa_us > 0 && ctx.r3.u32 < 1000) {
    std::this_thread::sleep_for(std::chrono::microseconds(pausa_us));
  }
  __imp__sub_8230C210(ctx, base);
}
static unsigned LeJogo(const unsigned char* base, unsigned onde) {
  const volatile unsigned char* p = base + onde;
  return unsigned(p[0]) << 24 | unsigned(p[1]) << 16 | unsigned(p[2]) << 8 | p[3];
}
// sub_8266C828(placa, saida) diz quantos quadros a placa ainda tem na fila, em saida[+8]. So
// sub_82384C88 a chama, num laco que pergunta sem descansar ate sobrar no maximo um: com a placa lenta
// isso ocupa um nucleo inteiro o tempo todo. SP_ESPERA_US da uma pausa entre as perguntas.
REX_EXTERN(__imp__sub_8266C828);
REX_HOOK_RAW(sub_8266C828) {
  static const long pausa_us = [] {
    const char* v = std::getenv("SP_ESPERA_US");
    return v ? std::atol(v) : 0L;
  }();
  const unsigned saida = ctx.r4.u32;
  __imp__sub_8266C828(ctx, base);
  if (pausa_us > 0 && LeJogo(base, saida + 8) + 1u >= 2u) {
    std::this_thread::sleep_for(std::chrono::microseconds(pausa_us));
  }
}
// sub_825284D0 cria o personagem quando um lugar carrega. Vindo de um save ([+868] cheio), ela liga o
// personagem a interface do jogo, guardada em 0x844E7FA8. Se ela ainda nao existe, o jogo le o endereco
// zero e cai (R36S, teste 23). Devolver 0 e a resposta da propria funcao para "tente no proximo quadro".
REX_EXTERN(__imp__sub_825284D0);
REX_HOOK_RAW(sub_825284D0) {
  using Relogio = std::chrono::steady_clock;
  static Relogio::time_point inicio;
  static int esperas = 0;
  // SP_TESTA_INTERFACE: quantas chamadas fingem que a interface nao esta pronta (so para teste).
  static int finge = std::getenv("SP_TESTA_INTERFACE") ? std::atoi(std::getenv("SP_TESTA_INTERFACE")) : 0;
  const unsigned save = LeJogo(base, ctx.r3.u32 + 868), tipo = LeJogo(base, ctx.r3.u32 + 24);
  const bool falta = LeJogo(base, 0x844E7FA8u) == 0;
  if (save && (falta || finge > 0)) {
    if (finge > 0) --finge;
    if (!esperas++) {
      inicio = Relogio::now();
      std::printf("[r36s] personagem do save espera a interface (falta %d)\n", int(falta));
      std::fflush(stdout);
    }
    if (Relogio::now() - inicio < std::chrono::seconds(30)) {
      ctx.r3.u64 = 0;
      return;
    }
  }
  std::printf("[r36s] cria personagem: save %d tipo %u interface %d, %d esperas\n", int(save != 0), tipo,
              int(!falta), esperas);
  std::fflush(stdout);
  esperas = 0;
  __imp__sub_825284D0(ctx, base);
}
// Anota a ordem das etapas do carregamento: explica quedas neste ponto.
REX_EXTERN(__imp__sub_825291E0);
REX_HOOK_RAW(sub_825291E0) {
  static unsigned etapa = ~0u, tela = ~0u;
  const unsigned e = LeJogo(base, ctx.r3.u32 + 12), i = LeJogo(base, 0x844E7FA8u);
  if (e != etapa || i != tela) {
    std::printf("[r36s] carregamento: etapa %u, interface %08X\n", e, i);
    std::fflush(stdout);
    etapa = e;
    tela = i;
  }
  __imp__sub_825291E0(ctx, base);
}
// sub_82552988(personagem, x, id) avisa que um item da lista [+328] terminou. Se o item ja saiu da lista,
// o jogo le o endereco 4 e cai (R36S, teste 26b, ao entrar na casa do Cartman). A funcao irma do
// cancelamento, sub_825528A8, so desconta e volta. O contador [+484] e o numero de itens da lista em
// uso ([+0] > 0) e pendentes ([+124]). So desconta se ele tiver mais que isso: sub_8254D038 pode ja ter
// descontado. Contador errado, para mais ou para menos, deixa o carregamento sem fim.
static void GravaJogo(unsigned char* base, unsigned onde, unsigned v) {
  for (int i = 0; i < 4; ++i) base[onde + i] = static_cast<unsigned char>(v >> (24 - 8 * i));
}
REX_EXTERN(__imp__sub_82552988);
REX_EXTERN(sub_82550E58);
REX_EXTERN(sub_8254D038);
REX_EXTERN(__imp__sub_82549200);
// Pergunta se a tabela r3 (item [+168]) tem uma chave. Item descarregado nao tem tabela: a resposta e nao.
REX_HOOK_RAW(sub_82549200) {
  if (!ctx.r3.u32) return;
  __imp__sub_82549200(ctx, base);
}
REX_HOOK_RAW(sub_82552988) {
  // SP_TESTA_SUMIU: a cada quantas chamadas fingir que o item sumiu (so para teste). Negativo so desconta.
  static const int testa = std::getenv("SP_TESTA_SUMIU") ? std::atoi(std::getenv("SP_TESTA_SUMIU")) : 0;
  static int chamadas = 0, sumidos = 0;
  const unsigned dono = ctx.r3.u32, id = ctx.r5.u32;
  unsigned pendentes = 0, voltas = 0, item = 0, solto = 0;
  bool achou = false;
  for (unsigned n = LeJogo(base, dono + 328); n && voltas < 4096; n = LeJogo(base, n + 176), ++voltas) {
    if (int(LeJogo(base, n)) > 0) {
      pendentes += LeJogo(base, n + 124) != 0;
      if (!achou && LeJogo(base, n + 112) == id) {
        achou = true;
        item = n;
      }
    } else if (!solto && LeJogo(base, n + 112) == id) {
      solto = n;  // Ja encerrado por sub_82556E80, mas o nome continua nele.
    }
  }
  ++chamadas;
  const bool finge = testa != 0 && chamadas % testa == 0;
  if (testa && achou) {
    std::printf("[r36s] confere: conta %u, pendentes %u, este pendente %u\n", LeJogo(base, dono + 484),
                pendentes, LeJogo(base, item + 124));
    std::fflush(stdout);
  }
  if (finge && achou && testa < 0) {
    GravaJogo(base, dono + 484, LeJogo(base, dono + 484) - 1);
    GravaJogo(base, item, 0);
    solto = item;
  } else if (finge && achou) {
    // Encerra o item como sub_82556E80, que desconta; depois o aviso segue como atrasado.
    const PPCContext antes = ctx;
    GravaJogo(base, item, 0);
    GravaJogo(base, item + 124, 1);
    ctx.r4.u64 = item;
    sub_8254D038(ctx, base);
    ctx = antes;
    solto = item;
  }
  if (achou && !finge) {
    __imp__sub_82552988(ctx, base);
    return;
  }
  const unsigned conta = LeJogo(base, dono + 484);
  const bool desconta = int(conta) > int(pendentes);
  if (sumidos++ < 40) {
    std::printf("[r36s] item %u do personagem %08X ja tinha sumido: chamada %d, conta %u, pendentes %u, "
                "nome %08X, aviso %08X, desconta %d%s\n",
                id, dono, chamadas, conta, pendentes, solto ? LeJogo(base, solto + 8) : 0, LeJogo(base, dono + 1888), int(desconta),
                finge ? " (teste)" : "");
    std::fflush(stdout);
  }
  if (solto) {
    // Devolve o item a lista so durante a rotina original: ela desconta, avisa quem espera pelo nome e,
    // quando a conta zera, da o personagem como pronto. Sem isso o carregamento nao termina.
    if (!desconta) GravaJogo(base, dono + 484, conta + 1);
    GravaJogo(base, solto, 1);
    __imp__sub_82552988(ctx, base);
    if (testa >= 0 && LeJogo(base, solto) == 1) GravaJogo(base, solto, 0);
    return;
  }
  if (desconta) GravaJogo(base, dono + 484, conta - 1);
  ctx.r3.u64 = dono;
  sub_82550E58(ctx, base);
}
#if defined(__linux__)
#include <cstdlib>
#include <ctime>
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>

// O jogo espera em lacos que chamam sched_yield sem parar e ocupam dois nucleos.
// SP_YIELD_US troca cada chamada por uma pausa curta, em microssegundos.
extern "C" __attribute__((visibility("default"))) int sched_yield() noexcept {
  static const long pausa_us = [] {
    const char* v = std::getenv("SP_YIELD_US");
    return v ? std::atol(v) : 0L;
  }();
  if (pausa_us <= 0) return static_cast<int>(syscall(SYS_sched_yield));
  timespec t{pausa_us / 1000000, (pausa_us % 1000000) * 1000};
  nanosleep(&t, nullptr);
  return 0;
}

// O ReXGlue guarda a memoria do console em /dev/shm, que por padrao so usa metade da RAM.
// memfd nao tem esse limite. O nome nao e reaberto por outro processo.
extern "C" __attribute__((visibility("default"))) int shm_open(const char* name, int, mode_t) {
  return static_cast<int>(syscall(SYS_memfd_create, name && *name == '/' ? name + 1 : "sp", 1U));
}
extern "C" __attribute__((visibility("default"))) int shm_unlink(const char*) { return 0; }
#endif

// sub_829AE2F8(canal) e sub_82995C30(voz, saida) passam o som pelos ate 4 efeitos de cada um (limitador,
// eco, graves). O bit 0x80 de [+196] e o "pular efeitos" do proprio motor de som: o som continua andando,
// so nao e enfeitado. SP_SOM=1 liga isso, porque no R36S o jogo esta mudo e as contas enchiam um nucleo.
static bool SomSimples() {
  static const bool v = std::getenv("SP_SOM") && std::atoi(std::getenv("SP_SOM")) >= 1;
  return v;
}
REX_EXTERN(__imp__sub_829AE2F8);
REX_HOOK_RAW(sub_829AE2F8) {
  if (SomSimples()) base[ctx.r3.u32 + 196] |= 0x80;
  __imp__sub_829AE2F8(ctx, base);
}
REX_EXTERN(__imp__sub_82995C30);
REX_HOOK_RAW(sub_82995C30) {
  if (SomSimples()) base[ctx.r3.u32 + 196] |= 0x80;
  __imp__sub_82995C30(ctx, base);
}

// SP_GRAVA=arquivo: grava o som que o jogo manda para a caixa (6 canais, 48 kHz), so para teste no PC.
// SP_OUVE=1: de 10 em 10 s anota, por saida de som, os pedacos (1875 = tempo certo), as pausas acima de
// 40 ms (som picotado), a maior pausa e quantos pedacos vieram mudos.
REX_EXTERN(__imp__sub_828D6938);
REX_HOOK_RAW(sub_828D6938) {
  using Relogio = std::chrono::steady_clock;
  struct Saida { unsigned quem; int n, pausas, mudos; long maior; Relogio::time_point ultimo, inicio; };
  static FILE* f = std::getenv("SP_GRAVA") ? std::fopen(std::getenv("SP_GRAVA"), "wb") : nullptr;
  static const bool ouve = std::getenv("SP_OUVE") && std::atoi(std::getenv("SP_OUVE")) >= 1;
  static thread_local Saida lista[4] = {};
  const unsigned bloco = ctx.r4.u32, quem = ctx.r3.u32;
  __imp__sub_828D6938(ctx, base);
  if (f) std::fwrite(base + bloco, 4, 1536, f);
  if (!ouve) return;
  for (Saida& s : lista) {
    if (s.quem && s.quem != quem) continue;
    const auto agora = Relogio::now();
    if (!s.quem) { s = {}; s.quem = quem; s.ultimo = s.inicio = agora; }
    const long us = long(std::chrono::duration_cast<std::chrono::microseconds>(agora - s.ultimo).count());
    s.ultimo = agora;
    ++s.n;
    if (us > 40000) ++s.pausas;
    if (us > s.maior) s.maior = us;
    unsigned tem = 0;
    for (unsigned k = 0; k < 6144; k += 64) tem |= *reinterpret_cast<const unsigned*>(base + bloco + k);
    if (!tem) ++s.mudos;
    if (agora - s.inicio >= std::chrono::seconds(10)) {
      std::printf("[r36s] som %x: %d pedacos, %d pausas, maior %ld ms, %d mudos\n", s.quem, s.n, s.pausas,
                  s.maior / 1000, s.mudos);
      std::fflush(stdout);
      s.n = s.pausas = s.mudos = 0;
      s.maior = 0;
      s.inicio = agora;
    }
    return;
  }
}
#include "r36s_filme.inc"
