// Camera do passeio mais perto do personagem. O nivel vem do menu do motor (SELECT tres vezes); SP_CAMERA=0..2 manda nele.
// Luta, cena, conversa em cena e menus ficam com a camera original. SP_VE_CAMERA=1 anota tudo.
#include <rex/ppc/hook.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#include <link.h>
#endif

namespace {
using Relogio = std::chrono::steady_clock;
constexpr unsigned kPersonagem = 0x843C7E7C;  // posicao x, y, z
constexpr unsigned kCena = 0x844F8504;        // 0 = nenhuma cena (Showtime::Manager)

float LeF(const unsigned char* base, unsigned onde) {
  uint32_t v;
  std::memcpy(&v, base + onde, 4);
  v = __builtin_bswap32(v);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
void GravaF(unsigned char* base, unsigned onde, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  v = __builtin_bswap32(v);
  std::memcpy(base + onde, &v, 4);
}
unsigned LeU(const unsigned char* base, unsigned onde) {
  uint32_t v;
  std::memcpy(&v, base + onde, 4);
  return __builtin_bswap32(v);
}
// O menu mora no motor. Se ele for antigo, a camera fica normal.
int Nivel() {
  static const char* fixo = std::getenv("SP_CAMERA");
  if (fixo) return std::atoi(fixo);
  using Le = int (*)();
  static Le le = nullptr;
  static int tenta = 0;
  if (!le && tenta++ < 600) {
#if defined(_WIN32)
    if (HMODULE m = GetModuleHandleA("rexgpu-xenos-r36srd.dll")) {
      le = reinterpret_cast<Le>(reinterpret_cast<void*>(GetProcAddress(m, "sp_camera_nivel")));
    }
#else
    // Procura entre as bibliotecas ja abertas: o nome gravado dentro do motor e outro.
    dl_iterate_phdr(
        [](dl_phdr_info* i, size_t, void* p) {
          if (!i->dlpi_name || !std::strstr(i->dlpi_name, "rexgpu-xenos")) return 0;
          if (void* m = dlopen(i->dlpi_name, RTLD_NOW | RTLD_NOLOAD)) {
            *static_cast<Le*>(p) = reinterpret_cast<Le>(dlsym(m, "sp_camera_nivel"));
          }
          return *static_cast<Le*>(p) ? 1 : 0;
        },
        &le);
#endif
  }
  return le ? le() : 0;
}
bool g_luta = false;
float g_z_minimo = -1e9f;
}  // namespace

// Combat::update roda so com o jogo em andamento; [+32] = 0 quando nao ha luta.
REX_EXTERN(__imp__sub_82517D50);
REX_HOOK_RAW(sub_82517D50) {
  const unsigned luta = ctx.r3.u32;
  __imp__sub_82517D50(ctx, base);
  const bool agora = LeU(base, luta + 32) != 0;
  if (agora != g_luta) {
    std::printf("[r36s] luta %s\n", agora ? "comecou" : "terminou");
    std::fflush(stdout);
  }
  g_luta = agora;
}

// sub_825038D8(limites, limites, r6 = menor centro, r7 = maior centro) diz ate onde a camera pode ir. Com o
// zoom maior o personagem sairia por baixo: o menor centro sobe ate ele caber, sem passar do cenario.
REX_EXTERN(__imp__sub_825038D8);
REX_HOOK_RAW(sub_825038D8) {
  const unsigned menor = ctx.r6.u32, maior = ctx.r7.u32;
  __imp__sub_825038D8(ctx, base);
  if (g_z_minimo > LeF(base, menor + 4)) GravaF(base, menor + 4, std::min(g_z_minimo, LeF(base, maior + 4)));
}
// sub_82505B40 e a camera das ruas e casas: escolhe a area da camera (60 bytes: centro x, z, ..., [16] zoom,
// [24]/[28] = 1 quando x/z acompanham o personagem), respeita as bordas do cenario e avisa o desenho. Sem
// area, o zoom vem de um numero fixo. Aumentar o zoom na entrada faz o jogo cuidar de todo o resto.
REX_EXTERN(__imp__sub_82505B40);
REX_EXTERN(sub_82503CF8);
REX_EXTERN(sub_8240D950);
REX_EXTERN(sub_8248A358);
REX_HOOK_RAW(sub_82505B40) {
  constexpr unsigned kZoomFixo = 0x82F5F628;
  static constexpr float kPerto[3] = {1.0f, 1.25f, 1.5f};
  static float k = 1.0f;
  const float dt = std::clamp(float(ctx.f1.f64), 0.0f, 0.25f);
  const float quer = g_luta || LeU(base, kCena) ? 1.0f : kPerto[std::clamp(Nivel(), 0, 2)];
  k += (quer - k) * std::min(1.0f, dt * 5.0f);
  if (std::fabs(quer - k) < 0.002f) k = quer;
  if (g_luta) k = 1.0f;
  auto c = ctx;
  sub_82503CF8(c, base);
  const unsigned area = c.r3.u32, onde = area ? area + 16 : kZoomFixo;
  const float zoom = LeF(base, onde), ax = area ? LeF(base, area) : 0, az = area ? LeF(base, area + 4) : 0;
  // Se o jogo ja aproximou nesta area (conversa, por exemplo), nao mexe.
  const bool usa = k > 1.0f && zoom > 0.5f && zoom < 1.25f;
  if (usa) {
    GravaF(base, onde, zoom * k);
    c = ctx;
    sub_8240D950(c, base);  // lugar atual; 0 enquanto nada carregou
    if (c.r3.u32) sub_8248A358(c, base);
    // Pes do personagem no maximo a 72% da metade de baixo, como na camera original da rua.
    if (c.r3.u32) {
      g_z_minimo = LeF(base, kPersonagem + 8) - LeF(base, c.r3.u32 + 504) - 0.72f * 9.0f / (zoom * k);
    }
    if (area && c.r3.u32) {
      const float ox = LeF(base, c.r3.u32 + 496), oz = LeF(base, c.r3.u32 + 504);
      const float px = LeF(base, kPersonagem) - ox, pz = LeF(base, kPersonagem + 8) - oz;
      const float w = 16.0f / zoom, h = 9.0f / zoom;
      // Eixo parado: chega perto do personagem sem sair da moldura original.
      if (LeU(base, area + 24) != 1 && std::fabs(px - ax) < w) {
        GravaF(base, area, std::clamp(px, ax - (w - w / k), ax + (w - w / k)));
      }
      if (LeU(base, area + 28) != 1 && std::fabs(pz - az) < h) GravaF(base, area + 4, pz - (pz - az) / k);
    }
  }
  static const bool ve = std::getenv("SP_VE_CAMERA") != nullptr;
  static Relogio::time_point antes;
  static const Relogio::time_point inicio = Relogio::now();
  const bool anota = ve && Relogio::now() - antes >= std::chrono::seconds(1);
  if (anota) {
    antes = Relogio::now();
    std::printf("[r36s] camera %ds: area %08X zoom %.2f k %.2f centro %.2f %.2f segue %u %u pessoa %.2f %.2f cena %u luta %d",
                int(std::chrono::duration<double>(antes - inicio).count()), area, zoom, k, ax, az,
                area ? LeU(base, area + 24) : 9, area ? LeU(base, area + 28) : 9, LeF(base, kPersonagem),
                LeF(base, kPersonagem + 8), LeU(base, kCena), int(g_luta));
  }
  __imp__sub_82505B40(ctx, base);
  g_z_minimo = -1e9f;
  if (usa) {
    GravaF(base, onde, zoom);
    if (area) {
      GravaF(base, area, ax);
      GravaF(base, area + 4, az);
    }
  }
  if (anota) {
    std::printf(" -> centro %.2f %.2f zoom %.2f\n", LeF(base, 0x82F5F6AC), LeF(base, 0x82F5F6B0), LeF(base, 0x82F5F6BC));
    std::fflush(stdout);
  }
}