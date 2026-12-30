// O cenario e desenho vetorial (Scaleform): o jogo troca cada curva por triangulos, com a folga que sub_824104F0
// entrega a sub_829C4110 (r4 = 16 numeros: [1] folga da curva, [2] folga da reta, [4] e [5] escala em que refaz a
// malha). Foi feito para 1280x720; o R36S desenha 480x270 e nao precisa de tantos pontos.
// SP_CURVA="curva,reta,menor,maior" troca os quatro; 0 deixa como o jogo pediu.
#include <rex/ppc/hook.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

REX_EXTERN(__imp__sub_829C4110);
REX_HOOK_RAW(sub_829C4110) {
  const unsigned p = ctx.r4.u32;
  auto le = [&](int i) {
    uint32_t v;
    std::memcpy(&v, base + p + i * 4, 4);
    v = __builtin_bswap32(v);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
  };
  auto mostra = [&](const char* n) {
    std::printf("[r36s] curvas %s:", n);
    for (int i = 0; i < 16; ++i) std::printf(" %g", double(le(i)));
    std::printf("\n");
    std::fflush(stdout);
  };
  mostra("do jogo");
  float q[4] = {};
  const char* t = std::getenv("SP_CURVA");
  if (t && std::sscanf(t, "%f,%f,%f,%f", &q[0], &q[1], &q[2], &q[3]) >= 1) {
    static constexpr int kOnde[4] = {1, 2, 4, 5};
    for (int i = 0; i < 4; ++i) {
      if (!(q[i] > 0)) continue;
      uint32_t v;
      std::memcpy(&v, &q[i], 4);
      v = __builtin_bswap32(v);
      std::memcpy(base + p + kOnde[i] * 4, &v, 4);
    }
    mostra("agora");
  }
  __imp__sub_829C4110(ctx, base);
}
// sub_82241BC0 faz a malha de uma peca; r6 traz as opcoes, e o bit 1 pede uma beirada extra de triangulos em volta
// de cada cor, so para suavizar a borda. SP_SEMBORDA=1 tira a beirada.
REX_EXTERN(__imp__sub_82241BC0);
REX_HOOK_RAW(sub_82241BC0) {
  static const bool tira = std::getenv("SP_SEMBORDA") != nullptr;
  static unsigned conta[8];
  static int vezes = 0;
  ++conta[ctx.r6.u32 & 7];
  if (++vezes % 2000 == 0) {
    std::printf("[r36s] malhas feitas %d, opcoes:", vezes);
    for (unsigned x : conta) std::printf(" %u", x);
    std::printf("\n");
    std::fflush(stdout);
  }
  if (tira) ctx.r6.u64 = ctx.r6.u32 & ~1u;
  __imp__sub_82241BC0(ctx, base);
}

// sub_82267A38 entrega a cor numero r4 (1..n) da peca r3: +16 = lista, +20 = quantas cores; r5 = {cor, figura}.
// O jogo nao confere o numero. Fora da lista ele le lixo, e a figura vira um endereco errado (queda na luta do teste 37).
// Medido no PC: numero 65535 numa peca de 16 cores, na luta dos elfos. Fora da lista, repete a ultima cor boa.
REX_EXTERN(__imp__sub_82267A38);
REX_HOOK_RAW(sub_82267A38) {
  auto l = [&](uint32_t a) {
    uint32_t v;
    std::memcpy(&v, base + a, 4);
    return __builtin_bswap32(v);
  };
  static const bool mede = std::getenv("SP_VE_CORES") != nullptr;
  static unsigned pedidos = 0, ruins = 0;
  const uint32_t eu = ctx.r3.u32, n = ctx.r4.u32, lista = l(eu + 16), quantas = l(eu + 20);
  ++pedidos;
  bool ruim = n == 0 || n > quantas || lista < 0x10000u;
  const uint32_t figura = lista < 0x10000u ? 0 : l(lista + n * 8 - 4);
  if (!ruim && figura && figura < 0x10000u) ruim = true;
  if (ruim) {
    ++ruins;
    if (ruins <= 40 || ruins % 1000 == 0) {
      std::printf("[r36s] cor fora da lista: numero %u de %u, lista %08x, figura %08x, chamou %08x (%u de %u pedidos)\n", n, quantas, lista, figura,
                  uint32_t(ctx.lr), ruins, pedidos);
      std::fflush(stdout);
    }
    if (!mede) return;  // r5 fica com a ultima cor boa
  }
  if (mede && pedidos % 20000 == 0) {
    std::printf("[r36s] cores pedidas %u, fora da lista %u\n", pedidos, ruins);
    std::fflush(stdout);
  }
  __imp__sub_82267A38(ctx, base);
}
