// Leitor do filme convertido (.spv): blocos 16x16 com movimento, DCT 8x8 e zstd por quadro.
// Contas so com inteiros: o R36S e o PC dao a mesma imagem. by jhowrob e Claude
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
namespace filme {
struct Cabeca {
  char marca[4];  // "SPV1"
  uint32_t larg, alt, quadros;
};
// Quadro: u32 tamanho comprimido, zstd de { u16 q; u32 n[4]; modos; vetores; cbp; coeficientes }
inline const uint8_t kZig[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
                                 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                                 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
                                 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
inline uint8_t Prende(int v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); }
// Passo de cada coeficiente: cresce devagar com a frequencia.
inline int Passo(int q, int pos, bool cor) {
  const int f = (pos & 7) + (pos >> 3);
  return q * (8 + f * (cor ? 3 : 2)) / 8;
}
inline void Lado(const int* e, int* s, int salto, int arred, int desce) {
  // Inversa de 8 pontos, base x 2^13 (jidctint).
  for (int i = 0; i < 8; ++i) {
    const int a0 = e[0], a1 = e[salto], a2 = e[2 * salto], a3 = e[3 * salto], a4 = e[4 * salto],
              a5 = e[5 * salto], a6 = e[6 * salto], a7 = e[7 * salto];
    int z1 = (a2 + a6) * 4433;
    const int t2 = z1 - a6 * 15137, t3 = z1 + a2 * 6270;
    const int t0 = (a0 + a4) * 8192, t1 = (a0 - a4) * 8192;
    const int p0 = t0 + t3, p3 = t0 - t3, p1 = t1 + t2, p2 = t1 - t2;
    int y1 = a7 + a1, y2 = a5 + a3, y3 = a7 + a3, y4 = a5 + a1;
    const int z5 = (y3 + y4) * 9633;
    y1 *= -7373;
    y2 *= -20995;
    y3 = y3 * -16069 + z5;
    y4 = y4 * -3196 + z5;
    const int q0 = a7 * 2446 + y1 + y3, q1 = a5 * 16819 + y2 + y4, q2 = a3 * 25172 + y2 + y3,
              q3 = a1 * 12299 + y1 + y4;
    s[0] = (p0 + q3 + arred) >> desce;
    s[7 * salto] = (p0 - q3 + arred) >> desce;
    s[salto] = (p1 + q2 + arred) >> desce;
    s[6 * salto] = (p1 - q2 + arred) >> desce;
    s[2 * salto] = (p2 + q1 + arred) >> desce;
    s[5 * salto] = (p2 - q1 + arred) >> desce;
    s[3 * salto] = (p3 + q0 + arred) >> desce;
    s[4 * salto] = (p3 - q0 + arred) >> desce;
    const int anda = salto == 8 ? 1 : 8;
    e += anda;
    s += anda;
  }
}
inline void Soma(int* c, int ultimo, uint8_t* p, int passo) {
  if (!ultimo) {
    const int v = (c[0] + 4) >> 3;
    for (int y = 0; y < 8; ++y, p += passo) {
      for (int x = 0; x < 8; ++x) p[x] = Prende(p[x] + v);
    }
    return;
  }
  int t[64];
  Lado(c, t, 8, 1 << 10, 11);
  Lado(t, t, 1, 1 << 17, 18);
  for (int y = 0; y < 8; ++y, p += passo) {
    for (int x = 0; x < 8; ++x) p[x] = Prende(p[x] + t[8 * y + x]);
  }
}
// Quadros com moldura de 32 pontos, para o movimento poder sair da imagem.
struct Tela {
  int larg = 0, alt = 0, passo = 0;
  std::vector<uint8_t> d;
  void Cria(int l, int a) {
    larg = l, alt = a, passo = l + 64;
    d.assign(size_t(passo) * (a + 64), 0);
  }
  uint8_t* Em(int x, int y) { return d.data() + (y + 32) * passo + x + 32; }
  const uint8_t* Em0(int x, int y) const { return d.data() + (y + 32) * passo + x + 32; }
  void Moldura() {
    for (int y = 0; y < alt; ++y) {
      std::memset(Em(-32, y), *Em(0, y), 32);
      std::memset(Em(larg, y), *Em(larg - 1, y), 32);
    }
    for (int y = 1; y <= 32; ++y) {
      std::memcpy(Em(-32, -y), Em(-32, 0), passo);
      std::memcpy(Em(-32, alt + y - 1), Em(-32, alt - 1), passo);
    }
  }
};
// Meio ponto: (mx,my) em metades.
template <int N>
inline void Leva(const uint8_t* de, int dp, int mx, int my, uint8_t* p, int passo) {
  de += (my >> 1) * dp + (mx >> 1);
  const int h = mx & 1, v = my & 1;
  for (int y = 0; y < N; ++y, de += dp, p += passo) {
    if (!h && !v) {
      std::memcpy(p, de, N);
    } else if (h && v) {
      for (int x = 0; x < N; ++x) p[x] = (de[x] + de[x + 1] + de[x + dp] + de[x + dp + 1] + 2) >> 2;
    } else {
      const uint8_t* o = h ? de + 1 : de + dp;
      for (int x = 0; x < N; ++x) p[x] = (de[x] + o[x] + 1) >> 1;
    }
  }
}
inline int Meio(int v) { return (v >> 1) | (v & 1); }
// Tamanhos multiplos de 16; o que sobra embaixo nao aparece.
struct Imagem {
  Tela t[3];
  void Cria(int l, int a) {
    l = (l + 15) & ~15, a = (a + 15) & ~15;
    t[0].Cria(l, a), t[1].Cria(l / 2, a / 2), t[2].Cria(l / 2, a / 2);
  }
};
inline void Preve(Imagem& de, Imagem& para, int bx, int by, int mx, int my) {
  Leva<16>(de.t[0].Em(bx * 16, by * 16), de.t[0].passo, mx, my, para.t[0].Em(bx * 16, by * 16), para.t[0].passo);
  for (int k = 1; k < 3; ++k) {
    Leva<8>(de.t[k].Em(bx * 8, by * 8), de.t[k].passo, Meio(mx), Meio(my), para.t[k].Em(bx * 8, by * 8),
            para.t[k].passo);
  }
}
inline bool Desenha(const std::vector<uint8_t>& d, Imagem& antes, Imagem& agora) {
  if (d.size() < 20) return false;
  uint32_t q, n[4];
  std::memcpy(&q, d.data(), 4);
  std::memcpy(n, d.data() + 4, 16);
  if (20 + uint64_t(n[0]) + n[1] + n[2] + n[3] != d.size()) return false;
  const uint8_t *m = d.data() + 20, *v = m + n[0], *c = v + n[1], *k = c + n[2], *fv = c, *fc = k, *fk = k + n[3];
  const int bl = agora.t[0].larg / 16, ba = agora.t[0].alt / 16;
  if (n[0] != uint32_t(bl * ba)) return false;
  int passos[2][64];
  for (int i = 0; i < 64; ++i) passos[0][i] = Passo(q, i, false), passos[1][i] = Passo(q, i, true);
  for (int by = 0; by < ba; ++by) {
    int ux = 0, uy = 0;
    for (int bx = 0; bx < bl; ++bx) {
      const int modo = *m++;  // bit 0 vetor, bit 1 coeficientes, bit 2 sem previsao
      int mx = 0, my = 0;
      if (modo & 1) {
        if (fv - v < 2) return false;
        ux = int8_t(ux + int8_t(v[0])), uy = int8_t(uy + int8_t(v[1]));
        v += 2;
        mx = ux, my = uy;
      }
      if (modo & 4) {
        for (int j = 0; j < 16; ++j) std::memset(agora.t[0].Em(bx * 16, by * 16 + j), 128, 16);
        for (int j = 0; j < 8; ++j) {
          std::memset(agora.t[1].Em(bx * 8, by * 8 + j), 128, 8);
          std::memset(agora.t[2].Em(bx * 8, by * 8 + j), 128, 8);
        }
      } else {
        // Nao passar da moldura.
        mx = std::clamp(mx, -2 * (bx * 16 + 15), 2 * (agora.t[0].larg - bx * 16 - 1));
        my = std::clamp(my, -2 * (by * 16 + 15), 2 * (agora.t[0].alt - by * 16 - 1));
        Preve(antes, agora, bx, by, mx, my);
      }
      if (!(modo & 2)) continue;
      if (c >= fc) return false;
      const int cbp = *c++;
      for (int b = 0; b < 6; ++b) {
        if (!(cbp >> b & 1)) continue;
        int w[64] = {}, pos = -1;
        for (;;) {
          if (k >= fk) return false;
          const int r = *k++;
          if (r == 255) break;
          pos += r + 1;
          if (pos > 63 || k >= fk) return false;
          int nivel = int8_t(*k++);
          if (nivel == -128) {
            if (fk - k < 2) return false;
            nivel = int16_t(k[0] | k[1] << 8);
            k += 2;
          }
          w[kZig[pos]] = nivel * passos[b > 3][kZig[pos]];
          if (pos == 63) break;
        }
        Tela& t = agora.t[b < 4 ? 0 : b - 3];
        const int x = b < 4 ? bx * 16 + (b & 1) * 8 : bx * 8, y = b < 4 ? by * 16 + (b >> 1) * 8 : by * 8;
        Soma(w, pos, t.Em(x, y), t.passo);
      }
    }
  }
  for (auto& t : agora.t) t.Moldura();
  return true;
}
#ifndef FILME_FERRAMENTA
struct Leitor {
  FILE* f = nullptr;
  Cabeca c{};
  Imagem im[2];
  unsigned feito = 0;
  std::vector<uint8_t> z, d;
  ~Leitor() {
    if (f) std::fclose(f);
  }
  bool Abre(const char* nome) {
    f = std::fopen(nome, "rb");
    if (!f || std::fread(&c, sizeof c, 1, f) != 1 || std::memcmp(c.marca, "SPV1", 4) || c.larg > 1920 || c.alt > 1088 || c.larg < 16 || c.alt < 16) return false;
    im[0].Cria(c.larg, c.alt), im[1].Cria(c.larg, c.alt);
    return true;
  }
  // Anda ate o quadro n (o primeiro e 1). Sempre em ordem: cada um depende do anterior.
  bool Ate(unsigned n) {
    n = std::min(n, c.quadros);
    while (feito < n) {
      uint32_t t = 0;
      if (std::fread(&t, 4, 1, f) != 1 || t > (8u << 20)) return feito > 0;
      z.resize(t);
      if (std::fread(z.data(), 1, t, f) != t) return feito > 0;
      const auto tam = rex::zstd::GetDecompressedSize(std::span<const uint8_t>(z));
      if (!tam || *tam > (16u << 20)) return feito > 0;
      d.resize(size_t(*tam));
      if (!rex::zstd::Decompress(std::span<const uint8_t>(z), std::span<uint8_t>(d))) return feito > 0;
      if (!Desenha(d, im[feito & 1], im[(feito & 1) ^ 1])) return feito > 0;
      ++feito;
    }
    return feito > 0;
  }
  void Copia(int k, unsigned char* p, unsigned passo, unsigned larg, unsigned alt) {
    Tela& t = im[feito & 1].t[k];
    larg = std::min({larg, passo, unsigned(t.larg)});
    alt = std::min(alt, unsigned(t.alt));
    for (unsigned y = 0; y < alt; ++y) std::memcpy(p + size_t(y) * passo, t.Em(0, y), larg);
  }
};
#endif
}  // namespace filme
