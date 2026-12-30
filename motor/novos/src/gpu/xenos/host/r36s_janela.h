#pragma once
// Janela da memoria do jogo que existe de verdade na placa (R36S).
// SP_GPU_BASE e SP_GPU_TAM em MB. Sem elas, os 512 MB inteiros.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <unordered_set>
namespace rex::gpu::r36s {
inline uint32_t LeMb(const char* n, uint32_t padrao) {
  const char* t = std::getenv(n);
  return t ? static_cast<uint32_t>(std::atoi(t)) : padrao;
}
inline uint32_t JanelaTam() {
  static const uint32_t v = LeMb("SP_GPU_TAM", 512) << 20;
  return v;
}
inline uint32_t JanelaBase() {
  static const uint32_t v = JanelaTam() == (512u << 20) ? 0 : LeMb("SP_GPU_BASE", 0) << 20;
  return v;
}
// SP_DETALHE (so no PC): arquivo com cada trabalho da placa, na ordem.
inline FILE* Detalhe() {
  static FILE* const f = std::getenv("SP_DETALHE") ? std::fopen(std::getenv("SP_DETALHE"), "wb") : nullptr;
  return f;
}
inline bool TemJanela() { return JanelaTam() < (512u << 20); }
// O trecho da memoria do jogo passa da janela que existe na placa.
inline bool ForaDaJanela(uint32_t inicio, uint64_t tamanho) {
  if (!TemJanela()) return false;
  const uint32_t b = JanelaBase(), t = JanelaTam();
  return inicio < b || inicio - b >= t || tamanho > t - (inicio - b);
}
// SP_RAPIDO e uma soma de cortes para a placa fraca:
// 1 pula desenho sem efeito e encolhe a area dos passes
// 2 troca de dono da profundidade por ponto, e nao por amostra
// 4 nao copia estencil que vem de uma imagem de cor
inline bool Rapido(int bit) {
  static const int v = std::getenv("SP_RAPIDO") ? std::atoi(std::getenv("SP_RAPIDO")) : 0;
  return (v & bit) != 0;
}
// 32 le direto as imagens comuns, sem as conversoes de precisao do console.
// 8 desenha em metade da largura e da altura.
inline uint32_t Meia() {
  static const uint32_t v = Rapido(8) ? 1 : 0;
  return v;
}
// SP_ESCALA: quantos pontos a placa desenha para cada 8 do jogo, com o corte 8 ligado.
// 4 e a metade (640x360), 3 da 480x270. So 2, 3 e 4: os blocos de 80x16 do console tem que dar inteiro.
inline uint32_t Oitavos() {
  static const uint32_t v = [] {
    if (!Meia()) return 8u;
    const uint32_t e = LeMb("SP_ESCALA", 4);
    return e >= 2 && e <= 4 ? e : 4u;
  }();
  return v;
}
inline float Escala() { return float(Oitavos()) / 8.0f; }
// Tamanho ou posicao do jogo, na imagem da placa.
inline uint32_t NaPlaca(uint32_t v) { return uint32_t(uint64_t(v) * Oitavos() >> 3); }
// 16 usa a imagem guardada direto, e so a escreve na memoria do jogo se alguem ler.
inline bool Atalho() {
  static const bool v = Rapido(16) && Rapido(8);
  return v;
}
// SP_PIPES: quantos pipelines de desenho ficam vivos. O driver do R36S so tem 16 MB para o codigo
// de todos eles; quando enche, a placa cai. 0 nao limita.
inline uint32_t Pipes() {
  static const uint32_t v = LeMb("SP_PIPES", 0);
  return v;
}
// SP_PASSADA: junta o quadro em menos passadas na tela. Soma de:
// 1 nao pinta de volta a tela que o jogo acabou de fotografar (fica igual)
// 2 apaga a tela no formato em que ela ja esta, sem converter ida e volta
// 4 deixa cor e profundidade presas juntas, para nao abrir outra passada
// 8 nao converte a imagem que o proximo desenho cobre inteira
// 16 nao fotografa a tela quando ninguem le aquela foto (conta por ordem no quadro)
// 32 nao fecha o envio no meio de uma passada so porque a lista do jogo acabou
// 64 copia a memoria nova do jogo antes dos desenhos do envio, sem cortar a passada
inline bool Passada(int bit) {
  static const int v = std::getenv("SP_PASSADA") ? std::atoi(std::getenv("SP_PASSADA")) : 0;
  return (v & bit) != 0;
}
// So a thread de video mexe: o desenho atual vale o dobro em pontos / cobre a area inteira.
inline bool& Dobra() {
  static bool v = false;
  return v;
}
inline bool& SemTroca() {
  static bool v = false;
  return v;
}
// SP_VERTICES: vertices por envio. O driver do R36S reserva de uma vez a memoria temporaria do envio
// e a placa cai quando ela nao cabe. 0 nao divide.
inline uint32_t Vertices() {
  static const uint32_t v = LeMb("SP_VERTICES", 0);
  return v;
}
// SP_JUNTOS: vertices, somando todos os envios que a placa ainda nao terminou. A memoria temporaria
// deles fica viva ao mesmo tempo. 0 nao limita.
inline uint32_t Juntos() {
  static const uint32_t v = LeMb("SP_JUNTOS", 0);
  return v;
}
// SP_INDICES: indices por envio. O driver reserva pelos vertices de verdade (a faixa), e um vertice
// costuma ser usado por uns 4 indices; contar cada indice como vertice corta o quadro a toa. Aqui os
// indices pesam na proporcao SP_VERTICES / SP_INDICES. 0 conta cada um como um vertice.
inline uint32_t Peso(uint32_t indices, uint32_t faixa) {
  static const uint32_t v = LeMb("SP_INDICES", 0);
  const uint32_t i = v && Vertices() ? uint32_t(uint64_t(indices) * Vertices() / v) : indices;
  return i > faixa ? i : faixa;
}
// SP_ETAPA: peso de cada passe, em vertices, nas contas de SP_VERTICES e SP_JUNTOS. Cada passe pega
// areas temporarias proprias, e a placa do R36S cai quando muitas vivem ao mesmo tempo.
inline uint32_t PesoEtapas(uint32_t passes) {
  static const uint32_t v = LeMb("SP_ETAPA", 0);
  return passes > 1 ? (passes - 1) * v : 0;
}
// SP_PASSES: um envio com este tanto de passes fecha antes do proximo desenho ou copia. A placa do
// R36S so tem 8 areas temporarias, quase sempre duas por passe, e cai quando falta uma, mesmo num
// envio com poucos vertices. 0 nao limita.
inline uint32_t Passes() {
  static const uint32_t v = LeMb("SP_PASSES", 0);
  return v;
}
// Quantos vertices o driver reserva para um desenho com indices: do menor ao maior indice usado,
// e nao a quantidade de indices. 65535 em 16 bits pode ser so o corte de tira.
template <typename T, typename F>
inline uint32_t Faixa(const T* p, uint32_t n, bool corte, F le) {
  // Sem desvios, para o compilador fazer varios de uma vez. O corte e o maior valor possivel, entao
  // nunca vira o menor; so precisa ficar fora do maior.
  const uint32_t fim = corte ? (sizeof(T) == 2 ? 0xFFFFu : 0xFFFFFFu) : UINT32_MAX;
  uint32_t a = UINT32_MAX, b = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t v = le(p[i]);
    const uint32_t w = v == fim ? 0 : v;
    a = v < a ? v : a;
    b = w > b ? w : b;
  }
  return a != fim && a <= b ? b - a + 1 : 0;
}
// SP_ALTURA: altura maxima, em linhas do jogo, das areas de desenho. O motor cria cada area com a
// maior altura que caberia no console; numa area estreita isso da 8192 linhas, e a memoria
// temporaria da placa do R36S nao aguenta. 0 nao limita.
inline uint32_t Altura() {
  static const uint32_t v = LeMb("SP_ALTURA", 0) & ~15u;
  return v;
}
// SP_REUSA: reaproveita listas de dados e imagens ja gravadas quando os desenhos se alternam.
// De quantos em quantos quadros a memoria toda e dada por velha e sobe de novo (0 ou 1: todo quadro).
inline uint32_t Vale() {
  static const uint32_t v = LeMb("SP_VALE", 0);
  return v;
}
inline bool Reusa() {
  static const bool v = LeMb("SP_REUSA", 0) != 0;
  return v;
}
// Sobe quando uma vista ou um amostrador e destruido: as listas guardadas podem apontar para ele.
inline std::atomic<uint32_t>& Destruidas() {
  static std::atomic<uint32_t> v{0};
  return v;
}
// SP_ENXUGA: ms que um pedaco de envio pode ficar parado antes de voltar para o sistema. 0 guarda
// para sempre o maior tamanho que ja precisou.
inline uint32_t Enxuga() {
  static const uint32_t v = LeMb("SP_ENXUGA", 0);
  return v;
}
// Tempo, em us, que o video ficou parado esperando o jogo.
inline std::atomic<uint64_t>& Ocioso() {
  static std::atomic<uint64_t> v{0};
  return v;
}
// SP_RELOGIO: ms de um quadro no jogo. O relogio do jogo anda devagar enquanto a placa trabalha
// e normal quando ela espera o jogo. Sem isso os videos perdem quadros e ficam verdes.
inline int Relogio() {
  static const int v = std::getenv("SP_RELOGIO") ? std::atoi(std::getenv("SP_RELOGIO")) : 0;
  return v;
}
inline std::atomic<double>& Ritmo() {
  static std::atomic<double> v{1.0};
  return v;
}
inline bool Perfil() {
  static const bool v = std::getenv("SP_PERFIL") != nullptr;
  return v;
}
// SP_RODA (so no PC): numero da foto que o motor pediu enquanto esconde um grupo por vez.
inline std::atomic<uint32_t>& FotoPedida() {
  static std::atomic<uint32_t> v{0};
  return v;
}
// Pipelines que nao escrevem nada: sem cor, sem profundidade e sem gravar memoria.
struct Inuteis {
  std::mutex m;
  std::unordered_set<uint64_t> v;
  void Marca(uint64_t p, bool inutil) {
    std::lock_guard<std::mutex> l(m);
    if (inutil) {
      v.insert(p);
    } else {
      v.erase(p);
    }
  }
  bool Tem(uint64_t p) {
    std::lock_guard<std::mutex> l(m);
    return v.count(p) != 0;
  }
};
inline Inuteis& ListaInuteis() {
  static Inuteis& i = *new Inuteis;
  return i;
}
}  // namespace rex::gpu::r36s
