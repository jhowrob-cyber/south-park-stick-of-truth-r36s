// Animacoes que ninguem olha.
//  SP_CENARIO=n : peca do cenario que ja repetiu a propria animacao n vezes para de avancar.
//                 Se o jogo mudar o quadro dela (porta, bau, coisa quebrada), volta na hora.
//  SP_PAINEL=n  : o painel (hud) e as dicas (tutorial) avancam 1 vez a cada n contas, com o tempo somado.
//  SP_VE_ANIM=1 : anota quantas pecas estao paradas.
#include <rex/ppc/hook.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>

namespace {
int Opcao(const char* nome) {
  const char* v = std::getenv(nome);
  return v ? std::atoi(v) : 0;
}
uint32_t L32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, base + a, 4);
  return __builtin_bswap32(v);
}
// Os objetos dos filmes ficam todos na memoria fisica do jogo.
bool Objeto(uint32_t a) { return a >= 0xA0000000u && a < 0xC0000000u; }

// Nome da peca: peca+68 -> dados; +8 -> no do texto; +0 -> texto.
const char* Nome(uint8_t* base, uint32_t x) {
  uint32_t a = L32(base, x + 68);
  if (!Objeto(a)) return "";
  a = L32(base, a + 8);
  if (!Objeto(a)) return "";
  a = L32(base, a);
  if (!Objeto(a)) return "";
  return reinterpret_cast<const char*>(base + a);
}

// Cenario: algum dono se chama "10204_..." (a fase) e nenhum dono e um boneco ("rig").
bool Cenario(uint8_t* base, uint32_t x) {
  for (int k = 0; k < 24 && Objeto(x); ++k, x = L32(base, x + 32)) {
    const char* n = Nome(base, x);
    if (!std::strncmp(n, "rig", 3)) return false;
    int d = 0;
    while (d < 6 && n[d] >= '0' && n[d] <= '9') ++d;
    if (d >= 4 && n[d] == '_') return true;
  }
  return false;
}

struct Peca {
  uint32_t id = 0, dono = 0, dados = 0;
  uint32_t quadro = 0;
  uint32_t vista = 0;
  uint16_t voltas = 0;
  uint16_t iguais = 0;
  uint8_t estado = 0;
  bool cenario = false;
};
constexpr int kIguais = 90;  // tantos quadros iguais: esta parada de qualquer jeito
std::unordered_map<uint32_t, Peca> g_pecas;
uint32_t g_conta = 0;
unsigned g_paradas = 0, g_andaram = 0, g_soltas = 0, g_teclas = 0;
uint32_t g_cenario = 0;  // filme do cenario (staging_area.gfx)

void Limpa() {
  for (auto i = g_pecas.begin(); i != g_pecas.end();) i = g_conta - i->second.vista > 300 ? g_pecas.erase(i) : std::next(i);
}
void Mostra(uint8_t* base) {
  static const bool ve = Opcao("SP_VE_ANIM") != 0;
  using Relogio = std::chrono::steady_clock;
  static auto antes = Relogio::now();
  static uint32_t conta = 0;
  if (Relogio::now() - antes < std::chrono::seconds(10)) return;
  antes = Relogio::now();
  const double n = g_conta > conta ? g_conta - conta : 1;
  conta = g_conta;
  std::printf("[r36s] animacoes por conta: %.0f andaram, %.0f do cenario paradas, %u soltas pelo jogo, %.1f teclas repetidas\n", g_andaram / n,
              g_paradas / n, g_soltas, g_teclas / n);
  if (ve) {
    std::map<std::string, int> q;
    for (auto& [x, p] : g_pecas) {
      static const int voltas = Opcao("SP_CENARIO");
      if (!p.cenario || (p.voltas < voltas && p.iguais < kIguais) || g_conta - p.vista > 5) continue;
      std::string s;
      uint32_t y = x;
      for (int k = 0; k < 12 && Objeto(y); ++k, y = L32(base, y + 32)) s = std::string(Nome(base, y)).substr(0, 40) + "." + s;
      ++q[s];
    }
    for (auto& [s, k] : q) std::printf("[r36s] parada %d %s\n", k, s.c_str());
  }
  std::fflush(stdout);
  g_paradas = g_andaram = g_soltas = g_teclas = 0;
}
}  // namespace

// Avanca um quadro de uma peca animada (sprite).
REX_EXTERN(__imp__sub_822381A0);
REX_HOOK_RAW(sub_822381A0) {
  static const int voltas = Opcao("SP_CENARIO");
  if (voltas <= 0) {
    __imp__sub_822381A0(ctx, base);
    return;
  }
  const uint32_t eu = ctx.r3.u32;
  const uint32_t id = L32(base, eu + 20), dono = L32(base, eu + 32), dados = L32(base, eu + 68);
  const uint32_t quadro = L32(base, eu + 160);
  Peca& p = g_pecas[eu];
  if (p.id != id || p.dono != dono || p.dados != dados || g_conta - p.vista > 300) {
    p = Peca{};
    p.id = id;
    p.dono = dono;
    p.dados = dados;
    p.quadro = quadro;
    p.cenario = Cenario(base, eu);
  }
  p.vista = g_conta;
  if (p.cenario) {
    const uint8_t estado = base[eu + 176];
    const bool parada = p.voltas >= voltas || p.iguais >= kIguais;
    if (quadro != p.quadro || estado != p.estado) {  // o jogo mexeu nela
      if (parada) {
        ++g_soltas;
        p.voltas = 0;
      } else if (quadro < p.quadro) {
        ++p.voltas;  // o proprio desenho mandou voltar ao comeco
      }
      p.iguais = 0;
      p.estado = estado;
    } else if (parada) {
      ++g_paradas;
      return;
    }
  }
  ++g_andaram;
  __imp__sub_822381A0(ctx, base);
  if (!p.cenario) return;
  const uint32_t novo = L32(base, eu + 160);
  if (novo < quadro && p.voltas < 1000) ++p.voltas;
  p.iguais = novo == quadro ? uint16_t(p.iguais < 1000 ? p.iguais + 1 : 1000) : 0;
  p.quadro = novo;
}

// Conta um filme inteiro (hud.gfx, tutorial.gfx, staging_area.gfx...).
REX_EXTERN(__imp__sub_823DF9E0);
REX_HOOK_RAW(sub_823DF9E0) {
  static const uint32_t cada = uint32_t(Opcao("SP_PAINEL"));
  if (!std::strncmp(reinterpret_cast<const char*>(base + ctx.r3.u32), "staging_area.gfx", 17)) g_cenario = L32(base, ctx.r3.u32 + 108);
  if (cada > 1) {
    struct Painel {
      double tempo = 0;
      uint32_t volta = 0;
      uint32_t vez = 0;
    };
    static Painel paineis[2];
    const char* n = reinterpret_cast<const char*>(base + ctx.r3.u32);
    const int qual = !std::strncmp(n, "hud.gfx", 8) ? 0 : !std::strncmp(n, "tutorial.gfx", 13) ? 1 : -1;
    if (qual >= 0) {
      Painel& p = paineis[qual];
      p.tempo += ctx.f1.f64;
      if ((p.vez++ + qual) % cada) {
        ctx.r3.u64 = p.volta;
        return;
      }
      ctx.f1.f64 = p.tempo;
      p.tempo = 0;
      __imp__sub_823DF9E0(ctx, base);
      p.volta = ctx.r3.u32;
      return;
    }
  }
  __imp__sub_823DF9E0(ctx, base);
}

// Chamada uma vez no comeco de GUI::update.
REX_EXTERN(__imp__sub_823F6FB8);
REX_HOOK_RAW(sub_823F6FB8) {
  ++g_conta;
  __imp__sub_823F6FB8(ctx, base);
  if (g_conta % 300 == 0) Limpa();
  Mostra(base);
}
// Enquanto o direcional fica apertado, o jogo repete a mesma tecla para o filme do cenario a cada conta.
// SP_TECLA=1: passa so o primeiro aperto e a soltura. Os menus continuam recebendo tudo.
REX_EXTERN(__imp__sub_821EB670);
REX_HOOK_RAW(sub_821EB670) {
  static const bool liga = Opcao("SP_TECLA") != 0;
  if (liga && ctx.r3.u32 == g_cenario && g_cenario) {
    static std::unordered_map<uint32_t, bool> apertadas;
    static uint32_t de = 0;
    if (de != g_cenario) {
      apertadas.clear();
      de = g_cenario;
    }
    const uint32_t e = ctx.r4.u32, tecla = L32(base, e + 8);
    if (tecla) {
      const bool agora = base[e + 15] != 0;
      bool& antes = apertadas[tecla];
      if (agora && antes) {
        ++g_teclas;
        return;
      }
      antes = agora;
    }
  }
  __imp__sub_821EB670(ctx, base);
}