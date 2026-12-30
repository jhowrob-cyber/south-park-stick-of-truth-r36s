// Ritmo das contas do jogo. sub_82385FA8 faz uma atualizacao quando passa 1/30 s (numero em
// 0x82F23F6C), mesmo que a placa so mostre 7 imagens por segundo: a maior parte das contas nunca
// aparece. SP_PASSO=66 deixa o intervalo acompanhar o tempo de cada imagem, ate 66 ms. O jogo recebe
// o tempo que passou (ate 250 ms), entao a velocidade dele nao muda.
#include <rex/ppc/hook.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
using Relogio = std::chrono::steady_clock;
constexpr unsigned kIntervalo = 0x82F23F6C;
constexpr float kNormal = 1.0f / 30.0f;
std::atomic<float> g_imagem{kNormal};  // segundos por imagem mostrada, media das ultimas
float Passo() {
  static const float v = [] {
    const char* e = std::getenv("SP_PASSO");
    return e ? std::clamp(float(std::atof(e)) / 1000.0f, kNormal, 0.1f) : 0.0f;
  }();
  return v;
}
// SP_SOBRA=80: a conta seguinte so vem depois de 80% do tempo de uma imagem, entao cada imagem tem
// uma conta e as que ninguem ve somem. Fica abaixo de 100% para o jogo nao esperar por si mesmo.
float Sobra() {
  static const float v = [] {
    const char* e = std::getenv("SP_SOBRA");
    return e ? std::clamp(float(std::atof(e)) / 100.0f, 0.0f, 0.9f) : 0.0f;
  }();
  return v;
}
}  // namespace

// sub_8266CD70 entrega a imagem pronta (VdSwap).
REX_EXTERN(__imp__sub_8266CD70);
REX_HOOK_RAW(sub_8266CD70) {
  __imp__sub_8266CD70(ctx, base);
  static Relogio::time_point antes = Relogio::now();
  const auto agora = Relogio::now();
  const float s = std::chrono::duration<float>(agora - antes).count();
  antes = agora;
  // Parada longa e carregamento: volta ao normal para nao atrasar as etapas.
  g_imagem = s > 0.6f ? kNormal : g_imagem * 0.8f + s * 0.2f;
}

REX_EXTERN(__imp__sub_82385FA8);
REX_HOOK_RAW(sub_82385FA8) {
  if (Passo() > 0.0f) {
    // So quando a tela esta mesmo lenta (menos de ~11 por segundo). O intervalo precisa ficar bem
    // abaixo do tempo da imagem: igual a ele, o jogo espera por si mesmo e fica preso em 15 FPS.
    const float i = g_imagem.load(std::memory_order_relaxed);
    const float alvo = Sobra() > 0.0f ? std::clamp(i * Sobra(), kNormal, Passo())
                       : i > Passo() * 1.35f ? Passo() : kNormal;
    uint32_t v;
    std::memcpy(&v, &alvo, 4);
    v = __builtin_bswap32(v);
    if (std::memcmp(base + kIntervalo, &v, 4)) std::memcpy(base + kIntervalo, &v, 4);
  }
  __imp__sub_82385FA8(ctx, base);
}