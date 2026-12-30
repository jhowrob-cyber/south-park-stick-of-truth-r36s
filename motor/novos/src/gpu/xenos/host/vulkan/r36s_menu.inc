// Menu do R36S: SELECT tres vezes abre. Mostra o FPS, os creditos e fecha o jogo.
// Desenha direto nos pontos da tela pronta, sem usar a placa.
#include "gpu/xenos/host/vulkan/r36s_letras.inc"

struct Pincel {
  uint32_t* p;
  static uint32_t Mistura(uint32_t f, uint32_t c, uint32_t a) {
    uint32_t r = 0xFF000000;
    for (int k = 0; k < 24; k += 8) {
      const uint32_t x = f >> k & 255, y = c >> k & 255;
      r |= ((x * (255 - a) + y * a + 127) / 255) << k;
    }
    return r;
  }
  void Caixa(int x, int y, int w, int h, uint32_t cor, uint32_t alfa) {
    for (int j = std::max(y, 0); j < std::min(y + h, int(kH)); ++j) {
      for (int i = std::max(x, 0); i < std::min(x + w, int(kW)); ++i) {
        uint32_t& d = p[size_t(j) * kW + size_t(i)];
        d = Mistura(d, cor, alfa);
      }
    }
  }
  static const Letra* Acha(const Fonte& f, const char*& t) {
    uint32_t c = static_cast<unsigned char>(*t++);
    if (c >= 0xC0 && *t) c = (c & 31) << 6 | (static_cast<unsigned char>(*t++) & 63);
    for (int i = 0; i < f.quantas; ++i) {
      if (f.letras[i].c == c) return &f.letras[i];
    }
    return nullptr;
  }
  static int Largura(const Fonte& f, const char* t) {
    int w = 0;
    while (*t) {
      const Letra* l = Acha(f, t);
      if (l) w += l->anda;
    }
    return w;
  }
  void Texto(const Fonte& f, int x, int y, const char* t, uint32_t cor) {
    while (*t) {
      const Letra* l = Acha(f, t);
      if (!l) continue;
      for (int j = 0; j < f.alto; ++j) {
        for (int i = 0; i < l->largo; ++i) {
          const int px = x + i - f.folga, py = y + j;
          if (px < 0 || py < 0 || px >= int(kW) || py >= int(kH)) continue;
          const uint8_t a = f.pontos[l->inicio + size_t(j) * l->largo + size_t(i)];
          if (!a) continue;
          uint32_t& d = p[size_t(py) * kW + size_t(px)];
          d = Mistura(d, cor, a);
        }
      }
      x += l->anda;
    }
  }
  void Centro(const Fonte& f, int y, const char* t, uint32_t cor) {
    Texto(f, (int(kW) - Largura(f, t)) / 2, y, t, cor);
  }
};

// Camera do passeio, lida pelo jogo (r36s_camera.cpp): 0 normal, 1 perto, 2 mais perto.
#if defined(_WIN32)
#define SP_EXPORTA __declspec(dllexport)
#else
#define SP_EXPORTA __attribute__((visibility("default")))
#endif
std::atomic<int> g_camera{0};

class Menu {
 public:
  enum Tecla { kCima = 1, kBaixo = 2, kOk = 4, kVolta = 8 };
  bool aberto = false, fps = false;
  void Le() {
    const char* arq = std::getenv("SP_MENU");
    g_camera = 1;
    FILE* f = arq ? std::fopen(arq, "rb") : nullptr;
    if (!f) return;
    fps = std::fgetc(f) == '1';
    const int c = std::fgetc(f) - '0';
    if (c >= 0 && c <= 2) g_camera = c;
    std::fclose(f);
  }
  void Abre() {
    aberto = true;
    creditos_ = certeza_ = false;
    item_ = 0;
  }
  // Devolve true quando e para fechar o jogo.
  bool Aperta(int t) {
    if (creditos_) {
      if (t & (kOk | kVolta)) creditos_ = false;
      return false;
    }
    if (t & kVolta) {
      aberto = false;
      return false;
    }
    if (t & (kCima | kBaixo)) {
      item_ = (item_ + (t & kCima ? 4 : 1)) % 5;
      certeza_ = false;
      return false;
    }
    if (!(t & kOk)) return false;
    if (item_ == 0) {
      fps = !fps;
      Guarda();
    } else if (item_ == 1) {
      g_camera = (g_camera + 1) % 3;
      Guarda();
    } else if (item_ == 2) {
      creditos_ = true;
    } else if (item_ == 3) {
      if (certeza_) return true;
      certeza_ = true;
    } else {
      aberto = false;
    }
    return false;
  }
  void Conta() {
    const auto ja = std::chrono::steady_clock::now();
    ++quadros_;
    const double s = std::chrono::duration<double>(ja - desde_).count();
    if (s >= 1.0) {
      valor_ = s < 5.0 ? int(quadros_ / s + 0.5) : 0;
      quadros_ = 0;
      desde_ = ja;
    }
  }
  void Contador(uint32_t* p) const {
    char t[24];
    std::snprintf(t, sizeof t, "%d FPS", valor_);
    Pincel q{p};
    q.Caixa(8, 8, Pincel::Largura(kFontePequena, t) + 16, kFontePequena.alto + 6, 0x000000, 170);
    q.Texto(kFontePequena, 16, 11, t, kAmarelo);
  }
  void Desenha(uint32_t* p) const {
    Pincel q{p};
    q.Caixa(0, 0, kW, kH, 0x000000, 120);
    q.Caixa(76, 56, 488, 368, kAmarelo, 255);
    q.Caixa(79, 59, 482, 362, 0x101A30, 255);
    q.Centro(kFonteGrande, 74, creditos_ ? "CRÉDITOS" : "SOUTH PARK NO R36S", kAmarelo);
    q.Caixa(110, 116, 420, 2, kAmarelo, 120);
    if (creditos_) {
      struct Linha { int y; bool grande; const char* t; uint32_t cor; };
      static const Linha linhas[] = {
          {132, false, "Adaptado para o R36S por", kCinza},
          {158, true, "jhowrob-cyber e Claude", 0xFFFFFF},
          {198, false, "github.com/jhowrob-cyber", kAmarelo},
          {242, false, "Feito com ReXGlue", 0xFFFFFF},
          {286, false, "Projeto de fãs, sem ligação com a Ubisoft,", kCinza},
          {312, false, "a Obsidian ou a South Park Digital Studios.", kCinza},
          {338, false, "Letras: Roboto (Apache 2.0)", kCinza},
      };
      for (const Linha& l : linhas) {
        q.Centro(l.grande ? kFonteGrande : kFontePequena, l.y, l.t, l.cor);
      }
      q.Centro(kFontePequena, 386, "B: voltar", kCinza);
      return;
    }
    const char* itens[5] = {"Mostrar FPS", "Câmera", "Créditos", certeza_ ? "Aperte A de novo para sair" : "Sair do jogo",
                            "Voltar ao jogo"};
    for (int i = 0; i < 5; ++i) {
      const int y = 130 + i * 46;
      const bool aqui = i == item_;
      if (aqui) q.Caixa(100, y - 7, 440, 44, kAmarelo, 255);
      q.Texto(kFonteGrande, 118, y, itens[i], aqui ? 0x101A30 : 0xFFFFFF);
      if (i <= 1) {
        static const char* const kPerto[3] = {"NORMAL", "PERTO", "MAIS PERTO"};
        const char* v = i ? kPerto[g_camera] : fps ? "SIM" : "NÃO";
        q.Texto(kFonteGrande, 522 - Pincel::Largura(kFonteGrande, v), y, v, aqui ? 0x101A30 : kAmarelo);
      }
    }
    q.Centro(kFontePequena, 358,
             certeza_ ? "O avanço só fica salvo nos pontos do jogo."
             : item_ == 1 ? "Vale só andando. Nas lutas fica normal." : "", kCinza);
    q.Centro(kFontePequena, 386, "A: escolher     B: voltar", kCinza);
  }

 private:
  static constexpr uint32_t kAmarelo = 0xF7C531, kCinza = 0xB8C0D0;
  void Guarda() const {
    const char* arq = std::getenv("SP_MENU");
    FILE* f = arq ? std::fopen(arq, "wb") : nullptr;
    if (!f) return;
    std::fputc(fps ? '1' : '0', f);
    std::fputc('0' + g_camera, f);
    std::fclose(f);
  }
  bool creditos_ = false, certeza_ = false;
  int item_ = 0, valor_ = 0;
  uint32_t quadros_ = 0;
  std::chrono::steady_clock::time_point desde_ = std::chrono::steady_clock::now();
};
