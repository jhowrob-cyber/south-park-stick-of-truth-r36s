/*
 * vigia - watches the story movie of the game and gets it out of a freeze.
 *
 * The includer provides vigia_le/vigia_poe (guest memory, big endian words) and vigia_diz (log).
 * It only acts on the movie of the current cutscene, after the game asked it to play, and only when
 * its frame number stopped. First it releases pause and file reading; if the movie still does not
 * move, it marks it as finished, which is what the game itself does on the last frame.
 *
 * by jhowrob and Claude
 */
#include <stdint.h>

#define G(alto, baixo) ((uint32_t)(((uint32_t)(alto) << 16) + (uint32_t)(baixo)))
#define V_TABELA G(-31686, -25216) /* 4 movies, 104 bytes each; word 0 = state */
#define V_BINK G(-31684, 11904)
#define V_FILA G(-31684, 11888)
#define V_CHAVE G(-31684, 11976)
#define V_OCUPADO G(-31995, 31304)
#define V_CENA G(-31665, -17968) /* cutscene object: +16 movie number, +136 asked to play */
#define V_UM G(-32256, 7196)     /* constant 1.0f, tells that the memory is the game's */

typedef struct {
  uint32_t bink, quadro;
  double desde;
  int etapa, falas, bloco;
  uint32_t dito[8];
} vigia_t;

static int vigia_le(uint32_t a, uint32_t* v);
static int vigia_poe(uint32_t a, uint32_t v);
static void vigia_diz(const char* f, ...);

static uint32_t vigia_u(uint32_t a) {
  uint32_t v = 0xffffffffu;
  return vigia_le(a, &v) ? v : 0xffffffffu;
}

/* The whole movie structure, to learn why it stopped. */
static void vigia_retrato(uint32_t b) {
  for (uint32_t k = 0; k < 1280; k += 32) {
    uint32_t x[8], soma = 0;
    for (uint32_t j = 0; j < 8; j++) soma |= x[j] = vigia_u(b + k + 4 * j);
    if (soma) {
      vigia_diz("[vigia]   +%d: %x %x %x %x %x %x %x %x\n", (int)k, x[0], x[1], x[2], x[3], x[4], x[5],
                x[6], x[7]);
    }
  }
}

static void vigia_passo(vigia_t* w, double t, double t1, double t2) {
  const uint32_t i = vigia_u(V_CENA + 16), toca = vigia_u(V_CENA + 136);
  uint32_t b = 0, est = 0;
  if (i < 4) {
    b = vigia_u(V_BINK + 4 * i);
    est = vigia_u(V_TABELA + 104 * i);
    if (b == 0xffffffffu) b = 0;
  }
  const uint32_t q = b ? vigia_u(b + 12) : 0;
  const uint32_t agora[8] = {i,
                             toca,
                             est,
                             b ? vigia_u(V_FILA + 4 * i) : 0,
                             vigia_u(V_CHAVE),
                             vigia_u(V_OCUPADO + 4),
                             b ? vigia_u(b + 280) : 0,
                             b};
  int mudou = 0;
  for (int k = 0; k < 8; k++) {
    mudou |= agora[k] != w->dito[k];
    w->dito[k] = agora[k];
  }
  if (b != w->bink || q != w->quadro || !b || toca != 1 || est < 4 || est > 5) {
    if (w->etapa == 1 && b && b == w->bink && q != w->quadro) {
      vigia_diz("[vigia] %.1f o video voltou a andar, quadro %d\n", t, (int)q);
    }
    w->bink = b;
    w->quadro = q;
    w->desde = t;
    w->etapa = 0;
    w->bloco = 0;
  }
  const double parado = t - w->desde;
  const int bloco = (int)parado / 4;
  if ((mudou || (bloco > w->bloco && bloco < 15)) && w->falas < 400) {
    w->falas++;
    w->bloco = bloco;
    vigia_diz("[vigia] %.1f video %d toca %d estado %d fila %d chave %d pausas %d ocupado %d parado %d "
              "quadro %d de %d marcas %x erro %d espera %d async %d %d reserva %d de %d\n",
              t, (int)i, (int)toca, (int)est, (int)agora[3], (int)agora[4], (int)agora[5],
              (int)vigia_u(V_OCUPADO), (int)agora[6], (int)q, b ? (int)vigia_u(b + 8) : 0,
              b ? (unsigned)vigia_u(b + 32) : 0u, b ? (int)vigia_u(b + 64) : 0,
              b ? (int)vigia_u(b + 72) : 0, b ? (int)vigia_u(b + 272) : 0,
              b ? (int)vigia_u(b + 276) : 0, b ? (int)vigia_u(b + 508) : 0,
              b ? (int)vigia_u(b + 504) : 0);
  }
  if (w->etapa == 0 && parado >= t1) {
    w->etapa = 1;
    vigia_diz("[vigia] %.1f parado no quadro %d: soltando\n", t, (int)q);
    vigia_retrato(b);
    vigia_poe(V_CHAVE, 1);
    if (agora[6]) {
      vigia_poe(b + 1140, 0);
      vigia_poe(b + 280, 0);
      vigia_poe(V_TABELA + 104 * i, 4);
    }
  } else if (w->etapa == 1 && parado >= t2) {
    w->etapa = 2;
    vigia_diz("[vigia] %.1f continua parado: dando o video por terminado\n", t);
    vigia_retrato(b);
    vigia_poe(V_TABELA + 104 * i, 6);
  }
}