// Filmes convertidos: as duas cenas pedidas tocam sem o decodificador Bink 2, que no R36S so faz 8 quadros
// por segundo. O filme vem de <SP_FILMES>/<nome>.spv; os demais continuam pelo caminho normal do jogo.
// SP_FILMES_GRAVA=<pasta>: no PC, guarda cada quadro pronto (metade do tamanho) para fazer o .spv.
#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include <rex/zstd.h>
#include "r36s_filme.h"
REX_EXTERN(__imp__sub_823C5420);
REX_EXTERN(__imp__sub_82D1FA90);
REX_EXTERN(__imp__sub_82D1BD50);
REX_EXTERN(sub_82D1EC80);
REX_EXTERN(sub_82D1F8E8);
REX_EXTERN(sub_82D1FA90);
REX_EXTERN(sub_82D1F178);
namespace filme {
constexpr unsigned kBinks = 0x843C2E80u;  // 4 filmes abertos
struct Aberto {
  std::string nome;
  std::unique_ptr<Leitor> leitor;
  FILE* grava = nullptr;
  double gasto = 0;
  unsigned feitos = 0;
};
static Aberto abertos[4];
static int Qual(const unsigned char* base, unsigned bink) {
  for (int i = 0; i < 4; ++i) {
    if (bink && LeJogo(base, kBinks + 4 * i) == bink) return i;
  }
  return -1;
}
struct Plano {
  unsigned char* p;
  unsigned passo;
};
// quadro: qual dos dois buffers do filme.
static bool Planos(unsigned char* base, unsigned bink, unsigned quadro, Plano* s, unsigned* larg, unsigned* alt) {
  const unsigned b = LeJogo(base, bink + 224);
  if (!b) return false;
  for (int i = 0; i < 3; ++i) {
    // Ordem no jogo: Y, Cr, Cb. Aqui: Y, Cb, Cr.
    const unsigned em = b + 24 + 48 * quadro + 12 * (i ? 3 - i : 0);
    const unsigned onde = LeJogo(base, em + 4);
    if (!onde) return false;
    s[i] = {base + onde, LeJogo(base, em + 8)};
  }
  *larg = LeJogo(base, b + 4);
  *alt = LeJogo(base, b + 8);
  return true;
}
}  // namespace filme
REX_HOOK_RAW(sub_823C5420) {
  const unsigned i = ctx.r3.u32, nome = ctx.r4.u32;
  if (i < 4 && nome) {
    auto& a = filme::abertos[i];
    if (a.grava) std::fclose(a.grava);
    if (a.feitos) {
      std::printf("[r36s] filme %s: %u quadros, %.1f ms cada\n", a.nome.c_str(), a.feitos, a.gasto / a.feitos);
      std::fflush(stdout);
    }
    a = {};
    for (unsigned k = 0; k < 60 && base[nome + k]; ++k) a.nome += char(base[nome + k]);
    static const char* pasta = std::getenv("SP_FILMES");
    static const char* grava = std::getenv("SP_FILMES_GRAVA");
    if (grava) {
      a.grava = std::fopen((std::string(grava) + "/" + a.nome + ".yuv").c_str(), "wb");
    } else if (pasta) {
      auto l = std::make_unique<filme::Leitor>();
      if (l->Abre((std::string(pasta) + "/" + a.nome + ".spv").c_str())) a.leitor = std::move(l);
    }
    std::printf("[r36s] filme aberto no lugar %u: %s%s\n", i, a.nome.c_str(), a.leitor ? " (convertido)" : "");
    std::fflush(stdout);
  }
  __imp__sub_823C5420(ctx, base);
  // SP_FILMES_CORRE: grava o filme inteiro de uma vez, sem esperar o relogio.
  if (i < 4 && filme::abertos[i].grava && std::getenv("SP_FILMES_CORRE") && filme::abertos[i].nome[2] == '1') {
    const auto r3 = ctx.r3;
    const unsigned bink = LeJogo(base, filme::kBinks + 4 * i), total = bink ? LeJogo(base, bink + 8) : 0;
    const unsigned ajudante = LeJogo(base, 0x82F2EE90u);
    for (unsigned n = 1; n <= total; ++n) {
      ctx.r3.u64 = bink;
      ctx.r4.s64 = -1;
      sub_82D1F8E8(ctx, base);
      if (n == total) break;
      ctx.r3.u64 = bink;
      sub_82D1F178(ctx, base);
      ctx.r3.u64 = bink;
      ctx.r4.u64 = ctx.r5.u64 = ajudante;
      sub_82D1FA90(ctx, base);
    }
    std::fclose(filme::abertos[i].grava);
    filme::abertos[i].grava = nullptr;
    std::printf("[r36s] filme gravado inteiro: %u quadros\n", total);
    std::fflush(stdout);
    ctx.r3 = r3;
  }
}
REX_HOOK_RAW(sub_82D1FA90) {
  const unsigned bink = ctx.r3.u32;
  const int i = filme::Qual(base, bink);
  // As cascas tem 640 de largura e quadros vazios: nunca vao para o decodificador, mesmo sem o .spv.
  const bool casca = i >= 0 && LeJogo(base, bink) == 640;
  if (i < 0 || (!filme::abertos[i].leitor && !casca) || LeJogo(base, bink + 272) || LeJogo(base, bink + 276)) {
    __imp__sub_82D1FA90(ctx, base);
    return;
  }
  auto& a = filme::abertos[i];
  const auto antes = std::chrono::steady_clock::now();
  const auto lr = ctx.lr;
  // O comeco e o fim do quadro sao os do proprio jogo; so a imagem vem de outro lugar.
  ctx.r4.u64 = LeJogo(base, bink + 1200);
  sub_82D1EC80(ctx, base);
  if (ctx.r3.u32) {
    const unsigned b = LeJogo(base, bink + 224);
    unsigned quadro = b ? LeJogo(base, b + 20) ^ 1u : 0u, larg = 0, alt = 0;
    if (b && !LeJogo(base, b + 28 + 48 * quadro)) quadro ^= 1u;
    filme::Plano s[3];
    if (a.leitor && a.leitor->Ate(LeJogo(base, bink + 12)) && filme::Planos(base, bink, quadro, s, &larg, &alt)) {
      for (int k = 0; k < 3; ++k) {
        a.leitor->Copia(k, s[k].p, s[k].passo, k ? larg / 2 : larg, k ? alt / 2 : alt);
      }
    }
    ctx.r3.u64 = bink;
    ctx.r4.u64 = LeJogo(base, bink + 1200) + 1;
    __imp__sub_82D1BD50(ctx, base);
  }
  ctx.lr = lr;
  ctx.r3.u64 = 0;
  a.gasto += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - antes).count();
  ++a.feitos;
}
REX_HOOK_RAW(sub_82D1BD50) {
  const unsigned bink = ctx.r3.u32;
  __imp__sub_82D1BD50(ctx, base);
  const int i = filme::Qual(base, bink);
  // O primeiro quadro termina antes de o jogo guardar o filme na lista? Entao Qual ja o acha: a lista e
  // escrita logo depois de abrir.
  if (i < 0 || !filme::abertos[i].grava) return;
  filme::Plano s[3];
  unsigned larg = 0, alt = 0;
  const unsigned b = LeJogo(base, bink + 224);
  if (!b || !filme::Planos(base, bink, LeJogo(base, b + 20), s, &larg, &alt)) return;
  std::vector<unsigned char> linha(640);
  for (int k = 0; k < 3; ++k) {
    const unsigned l = k ? 320 : 640, h = k ? 180 : 360;
    for (unsigned y = 0; y < h; ++y) {
      const unsigned char *p = s[k].p + 2 * y * s[k].passo, *q = p + s[k].passo;
      for (unsigned x = 0; x < l; ++x) linha[x] = (p[2 * x] + p[2 * x + 1] + q[2 * x] + q[2 * x + 1] + 2) / 4;
      std::fwrite(linha.data(), 1, l, filme::abertos[i].grava);
    }
  }
  static int ditos = 0;
  if (ditos++ < 3) {
    std::printf("[r36s] gravo quadro %u, buffer %ux%u passo %u\n", LeJogo(base, bink + 12), larg, alt, s[0].passo);
    std::fflush(stdout);
  }
}
