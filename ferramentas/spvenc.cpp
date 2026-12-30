// yuv (I420 640x360) -> .spv.  spvenc in.yuv out.raw larg alt q
#define _CRT_SECURE_NO_WARNINGS
#define FILME_FERRAMENTA
#include "r36s_filme.h"
#include <cmath>
#include <string>
#include <cstdlib>
#include <thread>
using namespace filme;
static double B[8][8];
static void Dct(const int* e, double* s) {
  double t[64];
  for (int y = 0; y < 8; ++y) for (int u = 0; u < 8; ++u) { double a = 0; for (int x = 0; x < 8; ++x) a += B[u][x] * e[8 * y + x]; t[8 * y + u] = a; }
  for (int u = 0; u < 8; ++u) for (int v = 0; v < 8; ++v) { double a = 0; for (int y = 0; y < 8; ++y) a += B[v][y] * t[8 * y + u]; s[8 * v + u] = a; }
}
template <int N> static int Sad(const uint8_t* a, int pa, const uint8_t* b, int pb) {
  int s = 0;
  for (int y = 0; y < N; ++y, a += pa, b += pb) for (int x = 0; x < N; ++x) s += std::abs(a[x] - b[x]);
  return s;
}
int main(int n, char** v) {
  const int L = atoi(v[3]), A = atoi(v[4]), Q = atoi(v[5]);
  const double zona = n > 6 ? atof(v[6]) : 0.38;
  for (int u = 0; u < 8; ++u) for (int x = 0; x < 8; ++x) B[u][x] = std::cos((2 * x + 1) * u * 3.14159265358979323846 / 16) * (u ? 0.5 : std::sqrt(0.125));
  FILE *f = fopen(v[1], "rb"), *o = fopen(v[2], "wb");
  Imagem org, im[2];
  org.Cria(L, A), im[0].Cria(L, A), im[1].Cria(L, A);
  const int bl = org.t[0].larg / 16, ba = org.t[0].alt / 16;
  std::vector<int> pmx(bl * ba), pmy(bl * ba);
  double soma = 0, pior = 1e9; unsigned quadros = 0; uint64_t bytes = 0;
  std::vector<uint8_t> lin(L);
  for (;; ++quadros) {
    bool ok = true;
    for (int k = 0; k < 3; ++k) {
      const int l = k ? L / 2 : L, a = k ? A / 2 : A;
      for (int y = 0; y < org.t[k].alt; ++y) {
        if (y < a) { if (fread(lin.data(), 1, l, f) != size_t(l)) { ok = false; break; } }
        memcpy(org.t[k].Em(0, y), lin.data(), l);
        for (int x = l; x < org.t[k].larg; ++x) *org.t[k].Em(x, y) = lin[l - 1];
      }
      if (!ok) break;
      org.t[k].Moldura();
    }
    if (!ok) break;
    Imagem &an = im[quadros & 1], &ag = im[(quadros & 1) ^ 1];
    struct Res { std::vector<uint8_t> s[4]; };
    std::vector<Res> res(ba);
    auto linha = [&](int by) {
      Res& r = res[by];
      int ux = 0, uy = 0;
      for (int bx = 0; bx < bl; ++bx) {
        const uint8_t* e = org.t[0].Em(bx * 16, by * 16); const int pe = org.t[0].passo;
        const Tela& ta = an.t[0];
        int mx = 0, my = 0, melhor = Sad<16>(e, pe, ta.Em0(bx * 16, by * 16), ta.passo);
        uint8_t tmp[256];
        const int lx0 = std::max(-2 * (bx * 16 + 15), -120), lx1 = std::min(2 * (ta.larg - bx * 16 - 1), 120);
        const int ly0 = std::max(-2 * (by * 16 + 15), -120), ly1 = std::min(2 * (ta.alt - by * 16 - 1), 120);
        auto custo = [&](int x, int y) {
          if (x < lx0 || x > lx1 || y < ly0 || y > ly1) return 1 << 30;
          int s;
          if (!((x | y) & 1)) s = Sad<16>(e, pe, ta.Em0(bx * 16 + x / 2, by * 16 + y / 2), ta.passo);
          else { Leva<16>(ta.Em0(bx * 16, by * 16), ta.passo, x, y, tmp, 16); s = Sad<16>(e, pe, tmp, 16); }
          return s + 4 * Q + (std::abs(x - ux) + std::abs(y - uy)) * Q / 8;
        };
        if (melhor > 256) {
          auto tenta = [&](int x, int y) { const int s = custo(x, y); if (s < melhor) { melhor = s, mx = x, my = y; return true; } return false; };
          tenta(ux, uy); tenta(pmx[by * bl + bx], pmy[by * bl + bx]);
          if (bx + 1 < bl) tenta(pmx[by * bl + bx + 1], pmy[by * bl + bx + 1]);
          if (by) tenta(pmx[(by - 1) * bl + bx], pmy[(by - 1) * bl + bx]);
          if (melhor > 1500) for (int y = -48; y <= 48; y += 4) for (int x = -96; x <= 96; x += 4) tenta(x, y);
          for (int p : {8, 4, 2, 1}) for (int g = 0; g < 12; ++g) {
            const int cx = mx, cy = my; bool m = false;
            for (int i = 0; i < 8; ++i) { static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1}; m |= tenta(cx + p * dx[i], cy + p * dy[i]); }
            if (!m) break;
          }
        }
        // Sem previsao quando o movimento nao ajuda.
        int media = 0; for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) media += e[y * pe + x]; media = (media + 128) >> 8;
        int liso = 0; for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) liso += std::abs(e[y * pe + x] - media);
        const bool novo = liso + 16 * Q + 200 < melhor;
        if (novo) mx = my = 0;
        pmx[by * bl + bx] = mx, pmy[by * bl + bx] = my;
        int modo = (mx || my ? 1 : 0) | (novo ? 4 : 0);
        if (modo & 1) { r.s[1].push_back(uint8_t(mx - ux)); r.s[1].push_back(uint8_t(my - uy)); ux = mx, uy = my; }
        if (novo) {
          for (int j = 0; j < 16; ++j) memset(ag.t[0].Em(bx * 16, by * 16 + j), 128, 16);
          for (int j = 0; j < 8; ++j) memset(ag.t[1].Em(bx * 8, by * 8 + j), 128, 8), memset(ag.t[2].Em(bx * 8, by * 8 + j), 128, 8);
        } else Preve(an, ag, bx, by, mx, my);
        int cbp = 0; std::vector<uint8_t> cf;
        for (int b = 0; b < 6; ++b) {
          const int k = b < 4 ? 0 : b - 3, x0 = b < 4 ? bx * 16 + (b & 1) * 8 : bx * 8, y0 = b < 4 ? by * 16 + (b >> 1) * 8 : by * 8;
          int d[64], w[64] = {}; double c[64];
          for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) d[8 * y + x] = *org.t[k].Em(x0 + x, y0 + y) - *ag.t[k].Em(x0 + x, y0 + y);
          Dct(d, c);
          int ult = -1, niv[64], grandes = 0;
          for (int i = 0; i < 64; ++i) {
            const int z = kZig[i], p = Passo(Q, z, k != 0);
            // A inversa espera a escala da DCT x 8 / 8 = valores normais.
            const double a = std::abs(c[z]) / p; int m = int(a + zona); if (i == 0) m = int(a + 0.45);
            niv[i] = c[z] < 0 ? -m : m; if (m) ult = i; grandes += m > 1 ? 9 : m;
          }
          if (ult < 0 || (grandes == 1 && ult > 5)) continue;
          cbp |= 1 << b;
          int zeros = 0;
          for (int i = 0; i <= ult; ++i) {
            if (!niv[i]) { ++zeros; continue; }
            cf.push_back(uint8_t(zeros)); zeros = 0;
            if (niv[i] >= -127 && niv[i] <= 127) cf.push_back(uint8_t(niv[i])); else { cf.push_back(0x80); cf.push_back(uint8_t(niv[i])); cf.push_back(uint8_t(niv[i] >> 8)); }
            w[kZig[i]] = niv[i] * Passo(Q, kZig[i], k != 0);
          }
          if (ult < 63) cf.push_back(255);
          Soma(w, ult, ag.t[k].Em(x0, y0), ag.t[k].passo);
        }
        if (cbp) { modo |= 2; r.s[2].push_back(uint8_t(cbp)); r.s[3].insert(r.s[3].end(), cf.begin(), cf.end()); }
        r.s[0].push_back(uint8_t(modo));
      }
    };
    {
      const int T = 4; std::vector<std::thread> t;
      for (int i = 0; i < T; ++i) t.emplace_back([&, i] { for (int by = i; by < ba; by += T) linha(by); });
      for (auto& x : t) x.join();
    }
    for (auto& t : ag.t) t.Moldura();
    std::vector<uint8_t> d(20); uint32_t q = Q; memcpy(d.data(), &q, 4);
    for (int k = 0; k < 4; ++k) { uint32_t m = 0; for (auto& r : res) m += uint32_t(r.s[k].size()); memcpy(d.data() + 4 + 4 * k, &m, 4); }
    for (int k = 0; k < 4; ++k) for (auto& r : res) d.insert(d.end(), r.s[k].begin(), r.s[k].end());
    // Prova: o leitor tem de dar a mesma imagem.
    static Imagem pv[2]; if (!quadros) pv[0].Cria(L, A), pv[1].Cria(L, A);
    if (!Desenha(d, pv[quadros & 1], pv[(quadros & 1) ^ 1])) { printf("ERRO leitor %u\n", quadros); return 1; }
    for (int k = 0; k < 3; ++k) if (pv[(quadros & 1) ^ 1].t[k].d != ag.t[k].d) { printf("ERRO diferente %u plano %d\n", quadros, k); return 1; }
    const uint32_t tam = uint32_t(d.size()); fwrite(&tam, 4, 1, o); fwrite(d.data(), 1, tam, o); bytes += tam;
    double e2 = 0; for (int y = 0; y < A; ++y) for (int x = 0; x < L; ++x) { const double z = *org.t[0].Em(x, y) - *ag.t[0].Em(x, y); e2 += z * z; }
    const double ps = e2 ? 10 * std::log10(255.0 * 255 * L * A / e2) : 60; soma += ps; pior = std::min(pior, ps);
  }
  fclose(o);
  printf("%u quadros, %.1f MB sem zstd, PSNR medio %.1f pior %.1f\n", quadros, bytes / 1048576.0, soma / quadros, pior);
}
