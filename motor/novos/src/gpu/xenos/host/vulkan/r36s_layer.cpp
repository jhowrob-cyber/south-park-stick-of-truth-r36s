// Camada do R36S: tela direta por DRM, sem janela, e ajustes para o Mali-G31.
// No PC, SP_SIMULA=1 faz a placa responder como o Mali do aparelho.
#include "gpu/xenos/host/vulkan/r36s_layer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <tuple>
#include <vector>

#include "gpu/xenos/host/vulkan/r36s_amostra.h"
#include "gpu/xenos/host/vulkan/r36s_mali.h"
#include "gpu/xenos/host/r36s_janela.h"
#include <rex/chrono.h>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// No Linux _exit encerra na hora; aqui o equivalente e este.
#define _exit(c) TerminateProcess(GetCurrentProcess(), (c))
#endif
#if defined(__linux__)
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <ucontext.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <linux/fb.h>
#include <linux/input.h>
#endif

namespace rex::gpu::vulkan::r36s {
namespace {

constexpr uint32_t kW = 640, kH = 480;

void Say(const char* f, ...) {
  va_list a;
  va_start(a, f);
  std::fputs("[r36s] ", stdout);
  std::vfprintf(stdout, f, a);
  std::fputc('\n', stdout);
  std::fflush(stdout);
  va_end(a);
}

bool Sim() {
  static const bool v = std::getenv("SP_SIMULA") != nullptr;
  return v;
}

// SP_SIMULA e uma soma: 1 extensoes e recursos, 2 limites, 4 formatos, 8 so a camada.
bool SimP(int bit) {
  static const int v = std::getenv("SP_SIMULA") ? std::atoi(std::getenv("SP_SIMULA")) : 0;
  return (v & bit) != 0;
}

PFN_vkGetInstanceProcAddr g_gipa;
PFN_vkGetDeviceProcAddr g_gdpa;
VkInstance g_instance;
VkPhysicalDevice g_phys;
bool g_fake_stores;
bool g_grava_no_vertice = true;
std::mutex g_sem_prof_m;
std::unordered_set<VkRenderPass> g_sem_prof;  // passes sem profundidade

void Etapa(int bit);

template <typename T>
T Inst(const char* n) {
  return reinterpret_cast<T>(g_gipa(g_instance, n));
}

VkResult List(const std::vector<VkExtensionProperties>& v, uint32_t* n, VkExtensionProperties* o) {
  if (!o) {
    *n = static_cast<uint32_t>(v.size());
    return VK_SUCCESS;
  }
  const uint32_t c = std::min<uint32_t>(*n, static_cast<uint32_t>(v.size()));
  std::copy_n(v.begin(), c, o);
  *n = c;
  return c < v.size() ? VK_INCOMPLETE : VK_SUCCESS;
}

void Add(std::vector<VkExtensionProperties>& v, const char* name) {
  VkExtensionProperties p = {};
  std::strncpy(p.extensionName, name, sizeof p.extensionName - 1);
  p.specVersion = 1;
  v.push_back(p);
}

const char* const kOurInstance[] = {"VK_KHR_surface", "VK_KHR_xcb_surface", "VK_KHR_win32_surface"};
bool IsOurs(const char* n) {
  for (const char* o : kOurInstance) {
    if (!std::strcmp(o, n)) return true;
  }
  return !std::strcmp(n, "VK_KHR_swapchain");
}

VKAPI_ATTR VkResult VKAPI_CALL EnumInstExt(const char* layer, uint32_t* n,
                                           VkExtensionProperties* o) {
  const auto real = reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(
      g_gipa(nullptr, "vkEnumerateInstanceExtensionProperties"));
  if (layer) return real(layer, n, o);
  uint32_t c = 0;
  real(nullptr, &c, nullptr);
  std::vector<VkExtensionProperties> v(c), r;
  real(nullptr, &c, v.data());
  for (const auto& e : v) {
    if (IsOurs(e.extensionName)) continue;
    if (SimP(1) && std::strcmp(e.extensionName, "VK_KHR_get_physical_device_properties2")) continue;
    r.push_back(e);
  }
  for (const char* e : kOurInstance) Add(r, e);
  return List(r, n, o);
}

VKAPI_ATTR VkResult VKAPI_CALL CreateInstance(const VkInstanceCreateInfo* ci,
                                              const VkAllocationCallbacks* al, VkInstance* out) {
  VkInstanceCreateInfo c = *ci;
  std::vector<const char*> e;
  for (uint32_t i = 0; i < c.enabledExtensionCount; ++i) {
    if (!IsOurs(c.ppEnabledExtensionNames[i])) e.push_back(c.ppEnabledExtensionNames[i]);
  }
  c.enabledExtensionCount = static_cast<uint32_t>(e.size());
  c.ppEnabledExtensionNames = e.data();
  const VkResult r =
      reinterpret_cast<PFN_vkCreateInstance>(g_gipa(nullptr, "vkCreateInstance"))(&c, al, out);
  Say("vkCreateInstance = %d", r);
  if (r == VK_SUCCESS) {
    g_instance = *out;
    Etapa(1);
  }
  return r;
}

VKAPI_ATTR VkResult VKAPI_CALL CreateSurface(VkInstance, const void*, const VkAllocationCallbacks*,
                                             VkSurfaceKHR* o) {
  *o = reinterpret_cast<VkSurfaceKHR>(static_cast<uintptr_t>(0x5036));
  return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL DestroySurface(VkInstance, VkSurfaceKHR, const VkAllocationCallbacks*) {}
VKAPI_ATTR VkBool32 VKAPI_CALL WinSupport(VkPhysicalDevice, uint32_t) { return VK_TRUE; }
VKAPI_ATTR VkResult VKAPI_CALL SurfSupport(VkPhysicalDevice, uint32_t, VkSurfaceKHR, VkBool32* o) {
  *o = VK_TRUE;
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL SurfCaps(VkPhysicalDevice, VkSurfaceKHR,
                                        VkSurfaceCapabilitiesKHR* o) {
  *o = {};
  o->minImageCount = 2;
  o->maxImageCount = 3;
  o->currentExtent = o->minImageExtent = o->maxImageExtent = {kW, kH};
  o->maxImageArrayLayers = 1;
  o->supportedTransforms = o->currentTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  o->supportedCompositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  o->supportedUsageFlags = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL SurfFormats(VkPhysicalDevice, VkSurfaceKHR, uint32_t* n,
                                           VkSurfaceFormatKHR* o) {
  if (o && *n) o[0] = {VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
  *n = 1;
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL SurfModes(VkPhysicalDevice, VkSurfaceKHR, uint32_t* n,
                                         VkPresentModeKHR* o) {
  if (o && *n) o[0] = VK_PRESENT_MODE_FIFO_KHR;
  *n = 1;
  return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL EnumDevExt(VkPhysicalDevice d, const char* layer, uint32_t* n,
                                          VkExtensionProperties* o) {
  const auto real =
      Inst<PFN_vkEnumerateDeviceExtensionProperties>("vkEnumerateDeviceExtensionProperties");
  if (layer) return real(d, layer, n, o);
  uint32_t c = 0;
  real(d, nullptr, &c, nullptr);
  std::vector<VkExtensionProperties> v(c), r;
  real(d, nullptr, &c, v.data());
  for (const auto& e : v) {
    bool keep = !IsOurs(e.extensionName);
    if (keep && SimP(1)) {
      keep = false;
      for (const char* m : kMaliExts) keep |= !std::strcmp(m, e.extensionName);
    }
    if (keep) r.push_back(e);
  }
  Add(r, "VK_KHR_swapchain");
  return List(r, n, o);
}

void FixFeatures(VkPhysicalDeviceFeatures* f) {
  if (SimP(1)) {
    auto* w = reinterpret_cast<VkBool32*>(f);
    for (int i = 0; i < 55; ++i) w[i] &= kMaliFeats[i];
  }
  if (!f->vertexPipelineStoresAndAtomics) {
    g_fake_stores = true;
    f->vertexPipelineStoresAndAtomics = VK_TRUE;
  }
}
VKAPI_ATTR void VKAPI_CALL Features(VkPhysicalDevice d, VkPhysicalDeviceFeatures* f) {
  g_phys = d;
  Inst<PFN_vkGetPhysicalDeviceFeatures>("vkGetPhysicalDeviceFeatures")(d, f);
  FixFeatures(f);
}
void FixProps(VkPhysicalDeviceProperties* p) {
  if (!SimP(2)) return;
  static_assert(sizeof(VkPhysicalDeviceProperties) == sizeof kMaliProps);
  // Alinhamentos e linhas exigidos pela placa do PC continuam valendo.
  const VkPhysicalDeviceLimits r = p->limits;
  std::memcpy(static_cast<void*>(p), kMaliProps, sizeof kMaliProps);
#define MAIOR(n) p->limits.n = std::max(p->limits.n, r.n);
  MAIOR(minUniformBufferOffsetAlignment)
  MAIOR(minStorageBufferOffsetAlignment)
  MAIOR(minTexelBufferOffsetAlignment)
  MAIOR(minMemoryMapAlignment)
  MAIOR(optimalBufferCopyOffsetAlignment)
  MAIOR(optimalBufferCopyRowPitchAlignment)
  MAIOR(nonCoherentAtomSize)
#undef MAIOR
}
VKAPI_ATTR void VKAPI_CALL Props(VkPhysicalDevice d, VkPhysicalDeviceProperties* p) {
  Inst<PFN_vkGetPhysicalDeviceProperties>("vkGetPhysicalDeviceProperties")(d, p);
  FixProps(p);
}
VKAPI_ATTR void VKAPI_CALL Formats(VkPhysicalDevice d, VkFormat f, VkFormatProperties* p) {
  Inst<PFN_vkGetPhysicalDeviceFormatProperties>("vkGetPhysicalDeviceFormatProperties")(d, f, p);
  if (!SimP(4)) return;
  for (const auto& m : kMaliFmts) {
    if (m[0] == static_cast<uint32_t>(f)) {
      p->linearTilingFeatures &= m[1];
      p->optimalTilingFeatures &= m[2];
      p->bufferFeatures &= m[3];
      return;
    }
  }
  *p = {};
}

// ---- dispositivo ----
struct Dev {
  VkDevice d;
#define F(n) PFN_vk##n n;
#define ALL                                                                                    \
  F(CreateImage) F(DestroyImage) F(GetImageMemoryRequirements) F(BindImageMemory)              \
  F(AllocateMemory) F(FreeMemory) F(CreateBuffer) F(DestroyBuffer)                             \
  F(GetBufferMemoryRequirements) F(BindBufferMemory) F(MapMemory) F(InvalidateMappedMemoryRanges) \
  F(CreateCommandPool) F(DestroyCommandPool) F(AllocateCommandBuffers) F(BeginCommandBuffer)   \
  F(EndCommandBuffer) F(CmdCopyImageToBuffer) F(CmdPipelineBarrier) F(CreateFence)             \
  F(DestroyFence) F(WaitForFences) F(ResetFences) F(QueueSubmit) F(QueueWaitIdle)              \
  F(CreateRenderPass) F(CreateShaderModule) F(DeviceWaitIdle) F(CreateGraphicsPipelines)       \
  F(CreateComputePipelines) F(CmdCopyBuffer) F(CmdBindIndexBuffer) F(UpdateDescriptorSets)    \
  F(CreatePipelineCache) F(GetPipelineCacheData) F(DestroyPipelineCache) F(DestroyDevice)  \
  F(CmdBeginRenderPass) F(CmdEndRenderPass) F(CmdBindPipeline) F(CmdDraw) F(CmdDrawIndexed)   \
  F(CmdDispatch) F(CmdCopyImage) F(CmdCopyBufferToImage) F(CmdFillBuffer) F(CmdClearColorImage)               \
  F(CmdBeginQuery) F(CmdEndQuery)
  ALL
#undef F
} g;
std::mutex g_queue;
VkQueue g_last_queue;
std::atomic<uint64_t> g_mem{0};

struct Slot {
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory mem = VK_NULL_HANDLE, bmem = VK_NULL_HANDLE;
  VkBuffer buf = VK_NULL_HANDLE;
  void* map = nullptr;
  VkCommandBuffer cb = VK_NULL_HANDLE;
  VkFence fence = VK_NULL_HANDLE;
  bool busy = false;
};
struct Chain {
  std::vector<Slot> s;
  VkCommandPool pool = VK_NULL_HANDLE;
  uint32_t next = 0;
  std::mutex m;
  std::condition_variable cv;
  std::vector<uint32_t> fila;
  bool fim = false;
  std::thread t;
};

#include "gpu/xenos/host/vulkan/r36s_menu.inc"

// ---- tela ----
class Screen {
 public:
  // Tela de carregando: imagem pronta (BGRA) mais a barra, que so anda com etapas reais.
  void Passo(int feitos, int total) {
    std::lock_guard<std::mutex> l(m_);
    const char* arq = std::getenv("SP_CARREGANDO");
    if (viva_ || !arq) return;
    if (fundo_.empty()) {
      fundo_.resize(size_t(kW) * kH);
      FILE* f = std::fopen(arq, "rb");
      const size_t lido = f ? std::fread(fundo_.data(), 4, fundo_.size(), f) : 0;
      if (f) std::fclose(f);
      if (lido != fundo_.size()) {
        Say("carregando: imagem nao abriu");
        return;
      }
    }
    if (!tried_) {
      tried_ = true;
      Open();
    }
    const uint32_t cheio = 123 + 394u * std::min(feitos, total) / total;
    for (uint32_t y = 414; y < 430; ++y) {
      for (uint32_t x = 123; x < 517; ++x) fundo_[size_t(y) * kW + x] = x < cheio ? 0xFFF7C531 : 0xFF1C2B4A;
    }
    Foto("carregando", feitos, fundo_.data());
    Put(fundo_.data());
  }
  void Foto(const char* tipo, uint32_t n, const uint32_t* p) {
    const char* dir = std::getenv("SP_FOTOS");
    if (!dir || fotos_ >= 80) return;
    ++fotos_;
    char nome[512];
    std::snprintf(nome, sizeof nome, "%s/%s-%05u.ppm", dir, tipo, n);
    FILE* f = std::fopen(nome, "wb");
    if (!f) return;
    std::vector<uint8_t> b(kW * kH * 3);
    for (size_t i = 0; i < kW * kH; ++i) {
      b[i * 3] = uint8_t(p[i] >> 16);
      b[i * 3 + 1] = uint8_t(p[i] >> 8);
      b[i * 3 + 2] = uint8_t(p[i]);
    }
    std::fprintf(f, "P6\n%u %u\n255\n", kW, kH);
    std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
  }
  bool AbreMenu() {
    std::lock_guard<std::mutex> l(m_);
    if (!viva_) return false;
    menu_.Abre();
    Refaz();
    return true;
  }
  bool Tecla(int t, bool* fechar) {
    std::lock_guard<std::mutex> l(m_);
    *fechar = menu_.Aperta(t);
    Refaz();
    return menu_.aberto;
  }
  void Show(uint32_t* p) {
    std::lock_guard<std::mutex> l(m_);
    ++n_;
    if (n_ == 1) Say("primeiro quadro na tela");
    if (n_ % 50 == 0) Say("mostrados %u", n_);
    if (!tried_) {
      tried_ = true;
      Open();
    }
    if (!viva_) {
      // Enquanto o jogo so manda quadro preto, a tela de carregando continua.
      if (!fundo_.empty() && Preto(p)) return;
      viva_ = true;
      Say("primeira imagem do jogo: quadro %u", n_);
    }
    static const uint32_t cada = std::getenv("SP_FOTO_CADA") ? uint32_t(std::atoi(std::getenv("SP_FOTO_CADA"))) : 0;
    if (cada) {
      if (n_ % cada == 0) {
        fotos_ = 0;
        Foto("vivo", (n_ / cada) % 24, p);
      }
    } else if (n_ == 1 || n_ == 10 || n_ == 30 || n_ % 150 == 0) Foto("quadro", n_, p);
    if (!leu_) {
      leu_ = true;
      menu_.Le();
    }
    menu_.Conta();
    static uint32_t pedida = 0;
    if (const uint32_t q = rex::gpu::r36s::FotoPedida().load(); q != pedida) {
      pedida = q;
      fotos_ = 0;
      Foto("roda", q, p);
    }
    if (com_menu_) limpo_.assign(p, p + size_t(kW) * kH);
    if (menu_.aberto) {
      Refaz();
      return;
    }
    if (menu_.fps) menu_.Contador(p);
    Put(p);
  }

 private:
  // Redesenha sobre o ultimo quadro do jogo, sem esperar o proximo: a placa pode estar lenta ou parada.
  void Refaz() {
    if (limpo_.empty()) return;
    pronto_ = limpo_;
    if (menu_.fps) menu_.Contador(pronto_.data());
    if (menu_.aberto) menu_.Desenha(pronto_.data());
    Foto("menu", ++fotos_menu_, pronto_.data());
    Put(pronto_.data());
  }
  Menu menu_;
  const bool com_menu_ = std::getenv("SP_MENU") != nullptr;
  bool leu_ = false;
  uint32_t fotos_menu_ = 0;
  std::vector<uint32_t> limpo_, pronto_;
  static bool Preto(const uint32_t* p) {
    for (size_t i = 0; i < size_t(kW) * kH; ++i) {
      if (p[i] & 0x00F0F0F0) return false;
    }
    return true;
  }
  uint32_t n_ = 0, fotos_ = 0;
  bool tried_ = false, viva_ = false;
  std::mutex m_;
  std::vector<uint32_t> fundo_;
#if defined(__linux__)
  int fd_ = -1;
  uint32_t crtc_ = 0, w_ = 0, h_ = 0, pitch_ = 0, conn_ = 0, atual_ = 0, bpp_ = 32;
  uint32_t fb_[2] = {};
  uint8_t* map_[2] = {};
  drm_mode_modeinfo mode_ = {};
  void Open() {
    if (OpenDrm()) return;
    if (fd_ >= 0) close(fd_);
    fd_ = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    fb_var_screeninfo v = {};
    fb_fix_screeninfo x = {};
    if (fd_ < 0 || ioctl(fd_, FBIOGET_VSCREENINFO, &v) || ioctl(fd_, FBIOGET_FSCREENINFO, &x)) {
      Say("tela: nem DRM nem fb0 abriram");
      return;
    }
    w_ = v.xres, h_ = v.yres, pitch_ = x.line_length, bpp_ = v.bits_per_pixel;
    void* m = mmap(nullptr, x.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    if (m != MAP_FAILED) map_[0] = map_[1] = static_cast<uint8_t*>(m) + v.yoffset * pitch_;
    Say("tela: fb0 %ux%u bpp=%u", w_, h_, bpp_);
  }
  bool OpenDrm() {
    fd_ = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (fd_ < 0) return Say("tela: card0 nao abriu"), false;
    Say("tela: master = %d", ioctl(fd_, DRM_IOCTL_SET_MASTER, 0));
    uint32_t conns[16] = {}, crtcs[16] = {}, encs[16] = {}, fbs[64] = {};
    drm_mode_card_res r = {};
    r.count_connectors = r.count_crtcs = r.count_encoders = 16;
    r.count_fbs = 64;
    r.connector_id_ptr = reinterpret_cast<uintptr_t>(conns);
    r.crtc_id_ptr = reinterpret_cast<uintptr_t>(crtcs);
    r.encoder_id_ptr = reinterpret_cast<uintptr_t>(encs);
    r.fb_id_ptr = reinterpret_cast<uintptr_t>(fbs);
    if (ioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &r)) return Say("tela: sem recursos"), false;
    for (uint32_t i = 0; i < r.count_connectors && i < 16 && !crtc_; ++i) {
      drm_mode_modeinfo modes[32] = {};
      uint32_t e[8] = {};
      drm_mode_get_connector c = {};
      c.connector_id = conns[i];
      if (ioctl(fd_, DRM_IOCTL_MODE_GETCONNECTOR, &c)) continue;
      const uint32_t nm = std::min(c.count_modes, 32u);
      if (c.connection != 1 || !nm) continue;
      c.count_modes = nm;
      c.count_props = 0;
      c.count_encoders = std::min(c.count_encoders, 8u);
      c.modes_ptr = reinterpret_cast<uintptr_t>(modes);
      c.encoders_ptr = reinterpret_cast<uintptr_t>(e);
      if (ioctl(fd_, DRM_IOCTL_MODE_GETCONNECTOR, &c)) continue;
      mode_ = modes[0];
      conn_ = conns[i];
      drm_mode_get_encoder en = {};
      en.encoder_id = c.encoder_id ? c.encoder_id : e[0];
      if (!ioctl(fd_, DRM_IOCTL_MODE_GETENCODER, &en)) {
        crtc_ = en.crtc_id;
        for (uint32_t k = 0; !crtc_ && k < r.count_crtcs; ++k) {
          if (en.possible_crtcs & (1u << k)) crtc_ = crtcs[k];
        }
      }
    }
    if (!crtc_) return Say("tela: sem painel ligado"), false;
    w_ = mode_.hdisplay, h_ = mode_.vdisplay;
    for (int i = 0; i < 2; ++i) {
      drm_mode_create_dumb d = {};
      d.width = w_, d.height = h_, d.bpp = 32;
      if (ioctl(fd_, DRM_IOCTL_MODE_CREATE_DUMB, &d)) return Say("tela: sem memoria"), false;
      pitch_ = d.pitch;
      drm_mode_fb_cmd f = {};
      f.width = w_, f.height = h_, f.pitch = d.pitch, f.bpp = 32, f.depth = 24, f.handle = d.handle;
      if (ioctl(fd_, DRM_IOCTL_MODE_ADDFB, &f)) return Say("tela: ADDFB falhou"), false;
      fb_[i] = f.fb_id;
      drm_mode_map_dumb m = {};
      m.handle = d.handle;
      if (ioctl(fd_, DRM_IOCTL_MODE_MAP_DUMB, &m)) return false;
      void* q = mmap(nullptr, d.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_,
                     static_cast<off_t>(m.offset));
      if (q == MAP_FAILED) return Say("tela: mmap falhou"), false;
      std::memset(q, 0, d.size);
      map_[i] = static_cast<uint8_t*>(q);
    }
    const bool ok = SetCrtc(0);
    Say("tela: DRM %ux%u %s", w_, h_, ok ? "ligada" : "SETCRTC falhou");
    return ok;
  }
  bool SetCrtc(int i) {
    drm_mode_crtc c = {};
    c.crtc_id = crtc_;
    c.fb_id = fb_[i];
    c.set_connectors_ptr = reinterpret_cast<uintptr_t>(&conn_);
    c.count_connectors = 1;
    c.mode = mode_;
    c.mode_valid = 1;
    return ioctl(fd_, DRM_IOCTL_MODE_SETCRTC, &c) == 0;
  }
  void Put(const uint32_t* p) {
    const int i = 1 - static_cast<int>(atual_);
    if (!map_[i]) return;
    const bool gira = w_ == kH && h_ == kW;
    for (uint32_t y = 0; y < h_; ++y) {
      uint8_t* l = map_[i] + size_t(y) * pitch_;
      if (!gira && bpp_ == 32 && w_ == kW && y < kH) {
        std::memcpy(l, p + size_t(y) * kW, kW * 4);
        continue;
      }
      for (uint32_t x = 0; x < w_; ++x) {
        const uint32_t sx = gira ? kW - 1 - y : x * kW / w_, sy = gira ? x : y * kH / h_;
        const uint32_t c = p[size_t(sy) * kW + sx];
        if (bpp_ == 16) {
          reinterpret_cast<uint16_t*>(l)[x] =
              uint16_t(((c >> 8) & 0xF800) | ((c >> 5) & 0x7E0) | ((c >> 3) & 0x1F));
        } else {
          reinterpret_cast<uint32_t*>(l)[x] = c;
        }
      }
    }
    if (fb_[i]) {
      drm_mode_crtc_page_flip f = {};
      f.crtc_id = crtc_;
      f.fb_id = fb_[i];
      if (ioctl(fd_, DRM_IOCTL_MODE_PAGE_FLIP, &f)) SetCrtc(i);
    }
    atual_ = static_cast<uint32_t>(i);
  }
#else
  void Open() {}
  void Put(const uint32_t*) {}
#endif
} g_screen;

// Cada etapa conta uma vez.
void Etapa(int bit) {
  static std::atomic<uint32_t> feitas{0};
  const uint32_t antes = feitas.fetch_or(1u << bit);
  if (antes >> bit & 1) return;
  int n = 0;
  for (uint32_t v = antes | 1u << bit; v; v &= v - 1) ++n;
  g_screen.Passo(n, 7);
}

uint32_t MemType(uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags must) {
  VkPhysicalDeviceMemoryProperties p;
  Inst<PFN_vkGetPhysicalDeviceMemoryProperties>("vkGetPhysicalDeviceMemoryProperties")(g_phys, &p);
  for (const VkMemoryPropertyFlags f : {want, must}) {
    for (uint32_t i = 0; i < p.memoryTypeCount; ++i) {
      if ((bits >> i & 1) && (p.memoryTypes[i].propertyFlags & f) == f) return i;
    }
  }
  return 0;
}

#include "gpu/xenos/host/vulkan/r36s_rastro.inc"

// SP_SAIR: SELECT + START por 2 segundos fecham o jogo. SP_MENU: SELECT tres vezes abre o menu.
// So olha o estado dos botoes, em paralelo ao controle do jogo, entao funciona mesmo com ele parado.
enum Botao { kBSelect = 16, kBStart = 32 };
#if defined(__linux__)
int AchaControle() {
  for (int i = 0; i < 32; ++i) {
    const std::string n = "/dev/input/event" + std::to_string(i);
    const int f = open(n.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (f < 0) continue;
    char nome[128] = {};
    if (ioctl(f, EVIOCGNAME(sizeof(nome) - 1), nome) > 0 && std::strstr(nome, "Gamepad")) return f;
    close(f);
  }
  return -1;
}
int LeBotoes(int fd) {
  unsigned char k[KEY_MAX / 8 + 1] = {};
  if (ioctl(fd, EVIOCGKEY(sizeof(k)), k) < 0) return -1;
  const auto preso = [&](int b) { return (k[b / 8] >> (b % 8) & 1) != 0; };
  // Mesma ordem do gamecontrollerdb.txt do R36S.
  return (preso(544) ? Menu::kCima : 0) | (preso(545) ? Menu::kBaixo : 0) |
         (preso(305) ? Menu::kOk : 0) | (preso(304) ? Menu::kVolta : 0) |
         (preso(704) ? kBSelect : 0) | (preso(705) ? kBStart : 0);
}
// Com o menu aberto os botoes sao so dele: o jogo nao recebe nada.
void Prende(int fd, bool sim) { ioctl(fd, EVIOCGRAB, sim ? 1 : 0); }
#elif defined(_WIN32)
// So para o teste no PC: o controle de mentira que fica ao lado do jogo.
int AchaControle() { return std::getenv("SP_SIMULA") && GetModuleHandleA("xinput1_4.dll") ? 1 : -1; }
int LeBotoes(int) {
  struct { DWORD n; WORD b; BYTE l, r; SHORT x[4]; } e = {};
  using Le = DWORD(WINAPI*)(DWORD, void*);
  static const Le le = reinterpret_cast<Le>(
      reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("xinput1_4.dll"), "XInputGetState")));
  if (!le || le(0, &e)) return -1;
  return (e.b & 1 ? Menu::kCima : 0) | (e.b & 2 ? Menu::kBaixo : 0) | (e.b & 0x1000 ? Menu::kOk : 0) |
         (e.b & 0x2000 ? Menu::kVolta : 0) | (e.b & 0x20 ? kBSelect : 0) | (e.b & 0x10 ? kBStart : 0);
}
void Prende(int, bool) {}
#endif
// O vigia roda ate o fim do processo: o motor nao pode sair da memoria antes dele.
void Fixa() {
#if defined(__linux__)
  Dl_info i = {};
  if (dladdr(reinterpret_cast<void*>(&Fixa), &i) && i.dli_fname) {
    dlopen(i.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);
  }
#elif defined(_WIN32)
  HMODULE m;
  GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                     reinterpret_cast<const char*>(&Fixa), &m);
  GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN, "xinput1_4.dll", &m);
#endif
}
// Se o jogo travou parado (nenhum quadro novo ha 5 s), anota onde cada thread esta antes de fechar.
// So roda na saida: um sinal no meio do jogo atrapalha as esperas da placa.
std::atomic<int64_t> g_ultimo_quadro{0};
int64_t AgoraMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch()).count();
}
void OndeParou() {
  const int64_t u = g_ultimo_quadro.load();
  if (!u || AgoraMs() - u < 5000) return;
  Say("travado ha %d s; onde cada thread esta:", int((AgoraMs() - u) / 1000));
#if defined(__linux__) && defined(__aarch64__)
  static uintptr_t pilha[24];
  static std::atomic<int> quantos;
  struct sigaction a = {};
  a.sa_flags = SA_SIGINFO | SA_RESTART;
  a.sa_sigaction = [](int, siginfo_t*, void* c) {
    const auto& m = static_cast<ucontext_t*>(c)->uc_mcontext;
    int n = 0;
    pilha[n++] = m.pc;
    pilha[n++] = m.regs[30];
    uintptr_t fp = m.regs[29];
    while (n < 24 && fp && !(fp & 7)) {
      uintptr_t v[2] = {};
      iovec para = {v, sizeof v}, de = {reinterpret_cast<void*>(fp), sizeof v};
      if (syscall(SYS_process_vm_readv, getpid(), &para, 1, &de, 1, 0) != ssize_t(sizeof v)) break;
      if (!v[1]) break;
      pilha[n++] = v[1];
      if (v[0] <= fp) break;
      fp = v[0];
    }
    quantos.store(n);
  };
  const int sinal = SIGRTMIN + 6;
  sigaction(sinal, &a, nullptr);
  const int eu = static_cast<int>(syscall(SYS_gettid));
  DIR* d = opendir("/proc/self/task");
  while (dirent* e = d ? readdir(d) : nullptr) {
    const int id = std::atoi(e->d_name);
    if (id <= 0 || id == eu) continue;
    char nome[32] = {}, onde[48] = {};
    const std::string p = std::string("/proc/self/task/") + e->d_name;
    for (auto [arq, b, tam] : {std::tuple{"/comm", nome, sizeof nome}, std::tuple{"/wchan", onde, sizeof onde}}) {
      if (FILE* q = std::fopen((p + arq).c_str(), "r")) {
        std::fread(b, 1, tam - 1, q);
        std::fclose(q);
        if (char* z = std::strchr(b, '\n')) *z = 0;
      }
    }
    quantos = 0;
    syscall(SYS_tgkill, getpid(), id, sinal);
    for (int i = 0; i < 40 && !quantos; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    std::string l;
    for (int i = 0; i < quantos; ++i) {
      Dl_info o = {};
      char b[160];
      if (dladdr(reinterpret_cast<void*>(pilha[i]), &o) && o.dli_fname) {
        const char* m = std::strrchr(o.dli_fname, '/');
        std::snprintf(b, sizeof b, " %.18s+%llx", m ? m + 1 : o.dli_fname,
                      static_cast<unsigned long long>(pilha[i] - reinterpret_cast<uintptr_t>(o.dli_fbase)));
      } else {
        std::snprintf(b, sizeof b, " %llx", static_cast<unsigned long long>(pilha[i]));
      }
      l += b;
    }
    Say("T %d %s (%s)%s", id, nome, onde, l.c_str());
  }
  if (d) closedir(d);
#endif
}
void VigiaSaida() {
#if defined(__linux__) || defined(_WIN32)
  static std::atomic<bool> ligado{false};
  const bool sair = std::getenv("SP_SAIR") != nullptr, menu = std::getenv("SP_MENU") != nullptr;
  if ((!sair && !menu) || ligado.exchange(true)) return;
  Fixa();
  std::thread([sair, menu] {
    int fd = AchaControle();
    for (int i = 0; fd < 0 && i < 20; ++i) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      fd = AchaControle();
    }
    Say("menu com SELECT 3 vezes e sair com SELECT + START: %s", fd < 0 ? "controle nao achado" : "ligado");
    if (fd < 0) return;
    using Relogio = std::chrono::steady_clock;
    Relogio::time_point juntos = {}, toques[3] = {};
    int antes = 0;
    bool aberto = false;
    for (;;) {
      std::this_thread::sleep_for(std::chrono::milliseconds(15));
      const int b = LeBotoes(fd);
      if (b < 0) return;
      const auto ja = Relogio::now();
      const int novo = b & ~antes, solto = antes & ~b;
      antes = b;
      if (sair && (b & kBSelect) && (b & kBStart)) {
        if (juntos == Relogio::time_point{}) juntos = ja;
        if (ja - juntos >= std::chrono::seconds(2)) {
          Say("fechado com SELECT + START");
          OndeParou();
          _exit(0);
        }
        toques[0] = toques[1] = toques[2] = {};
        continue;
      }
      juntos = {};
      if (!menu) continue;
      if (aberto) {
        if (novo & 15) {
          bool fechar = false;
          aberto = g_screen.Tecla(novo & 15, &fechar);
          if (fechar) {
            Say("fechado pelo menu");
            OndeParou();
            _exit(0);
          }
        }
        if (!aberto) {
          // O jogo so volta a ouvir com tudo solto, senao o ultimo aperto escapa para ele.
          for (int i = 0; i < 200 && LeBotoes(fd) > 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
          }
          Prende(fd, false);
          antes = 0;
        }
        continue;
      }
      if (novo & ~kBSelect) toques[0] = toques[1] = toques[2] = {};
      if (solto & kBSelect) {
        // Abre ao soltar o terceiro toque: assim o jogo tambem ve o botao solto.
        toques[0] = toques[1];
        toques[1] = toques[2];
        toques[2] = ja;
        if (toques[0] != Relogio::time_point{} && ja - toques[0] < std::chrono::milliseconds(1300) &&
            g_screen.AbreMenu()) {
          Prende(fd, true);
          aberto = true;
          toques[0] = toques[1] = toques[2] = {};
          Say("menu aberto");
        }
      }
    }
  }).detach();
#endif
}

void Loop(Chain* c) {
  for (;;) {
    uint32_t i;
    {
      std::unique_lock<std::mutex> l(c->m);
      c->cv.wait(l, [&] { return c->fim || !c->fila.empty(); });
      if (c->fila.empty()) return;
      i = c->fila.front();
      c->fila.erase(c->fila.begin());
    }
    Slot& s = c->s[i];
    if (g.WaitForFences(g.d, 1, &s.fence, VK_TRUE, 5000000000ull) == VK_SUCCESS) {
      VkMappedMemoryRange r = {VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, s.bmem, 0,
                               VK_WHOLE_SIZE};
      g.InvalidateMappedMemoryRanges(g.d, 1, &r);
      g_ultimo_quadro = AgoraMs();
      g_screen.Show(static_cast<uint32_t*>(s.map));
    } else {
      Say("quadro nao terminou na placa");
    }
    {
      std::lock_guard<std::mutex> l(c->m);
      s.busy = false;
    }
    c->cv.notify_all();
  }
}

VKAPI_ATTR void VKAPI_CALL DestroySwapchain(VkDevice d, VkSwapchainKHR h,
                                            const VkAllocationCallbacks*) {
  auto* c = reinterpret_cast<Chain*>(h);
  if (!c) return;
  {
    std::lock_guard<std::mutex> l(c->m);
    c->fim = true;
  }
  c->cv.notify_all();
  if (c->t.joinable()) c->t.join();
  {
    std::lock_guard<std::mutex> l(g_queue);
    g.DeviceWaitIdle(d);
  }
  for (Slot& s : c->s) {
    g.DestroyImage(d, s.image, nullptr);
    g.DestroyBuffer(d, s.buf, nullptr);
    g.FreeMemory(d, s.mem, nullptr);
    g.FreeMemory(d, s.bmem, nullptr);
    g.DestroyFence(d, s.fence, nullptr);
  }
  g.DestroyCommandPool(d, c->pool, nullptr);
  delete c;
}

VKAPI_ATTR VkResult VKAPI_CALL CreateSwapchain(VkDevice d, const VkSwapchainCreateInfoKHR* ci,
                                               const VkAllocationCallbacks*, VkSwapchainKHR* out) {
  auto* c = new Chain;
  c->s.resize(std::max(ci->minImageCount, 2u));
  bool ok = true;
  VkCommandPoolCreateInfo pi = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  ok &= !g.CreateCommandPool(d, &pi, nullptr, &c->pool);
  for (Slot& s : c->s) {
    VkImageCreateInfo ii = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = ci->imageFormat;
    ii.extent = {ci->imageExtent.width, ci->imageExtent.height, 1};
    ii.mipLevels = ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.usage = ci->imageUsage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    ok &= !g.CreateImage(d, &ii, nullptr, &s.image);
    if (!ok) break;
    VkMemoryRequirements r;
    g.GetImageMemoryRequirements(d, s.image, &r);
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, r.size,
                               MemType(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0)};
    ok = !g.AllocateMemory(d, &ai, nullptr, &s.mem) && !g.BindImageMemory(d, s.image, s.mem, 0);
    if (!ok) break;
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = VkDeviceSize(kW) * kH * 4;
    bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    ok = !g.CreateBuffer(d, &bi, nullptr, &s.buf);
    if (!ok) break;
    g.GetBufferMemoryRequirements(d, s.buf, &r);
    ai.allocationSize = r.size;
    ai.memoryTypeIndex =
        MemType(r.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    VkFenceCreateInfo fi = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkCommandBufferAllocateInfo ca = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr,
                                      c->pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    ok = !g.AllocateMemory(d, &ai, nullptr, &s.bmem) && !g.BindBufferMemory(d, s.buf, s.bmem, 0) &&
         !g.MapMemory(d, s.bmem, 0, VK_WHOLE_SIZE, 0, &s.map) &&
         !g.CreateFence(d, &fi, nullptr, &s.fence) && !g.AllocateCommandBuffers(d, &ca, &s.cb);
    if (!ok) break;
    VkCommandBufferBeginInfo b = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    g.BeginCommandBuffer(s.cb, &b);
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr,
                          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT};
    g.CmdPipelineBarrier(s.cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 1, &mb, 0, nullptr, 0, nullptr);
    VkBufferImageCopy k = {};
    k.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    k.imageExtent = {kW, kH, 1};
    g.CmdCopyImageToBuffer(s.cb, s.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s.buf, 1, &k);
    mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g.CmdPipelineBarrier(s.cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1,
                         &mb, 0, nullptr, 0, nullptr);
    ok = !g.EndCommandBuffer(s.cb);
  }
  Say("swapchain propria %ux%u, %zu imagens: %s", ci->imageExtent.width, ci->imageExtent.height,
      c->s.size(), ok ? "ok" : "FALHOU");
  c->t = std::thread(Loop, c);
  VigiaSaida();
  if (!ok) {
    DestroySwapchain(d, reinterpret_cast<VkSwapchainKHR>(c), nullptr);
    return VK_ERROR_INITIALIZATION_FAILED;
  }
  *out = reinterpret_cast<VkSwapchainKHR>(c);
  Etapa(4);
  return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL GetImages(VkDevice, VkSwapchainKHR h, uint32_t* n, VkImage* o) {
  auto* c = reinterpret_cast<Chain*>(h);
  if (o) {
    for (uint32_t i = 0; i < *n && i < c->s.size(); ++i) o[i] = c->s[i].image;
  }
  *n = static_cast<uint32_t>(c->s.size());
  return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL Acquire(VkDevice, VkSwapchainKHR h, uint64_t, VkSemaphore sem,
                                       VkFence fence, uint32_t* out) {
  auto* c = reinterpret_cast<Chain*>(h);
  uint32_t i;
  {
    std::unique_lock<std::mutex> l(c->m);
    i = c->next;
    c->next = (c->next + 1) % static_cast<uint32_t>(c->s.size());
    c->cv.wait(l, [&] { return !c->s[i].busy; });
  }
  *out = i;
  VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.signalSemaphoreCount = sem ? 1 : 0;
  si.pSignalSemaphores = &sem;
  std::lock_guard<std::mutex> l(g_queue);
  return g.QueueSubmit(g_last_queue, 1, &si, fence);
}

VKAPI_ATTR VkResult VKAPI_CALL Present(VkQueue q, const VkPresentInfoKHR* p) {
  if (const int alvo = rex::gpu::r36s::Relogio()) {
    static auto antes = std::chrono::steady_clock::now();
    static double ocupado = 0;
    static uint64_t ocioso = 0;
    static uint32_t n = 0;
    const auto agora = std::chrono::steady_clock::now();
    const uint64_t o = rex::gpu::r36s::Ocioso().load();
    const double ms = std::chrono::duration<double, std::milli>(agora - antes).count() -
                      double(o - ocioso) / 1000.0;
    antes = agora;
    ocioso = o;
    if (ms > 0 && ms < 2000) ocupado = ocupado ? ocupado * 0.8 + ms * 0.2 : ms;
    // Dois tercos do quadro passam com a placa ocupada, e sobra um terco para o jogo.
    const double e = ocupado > 0 ? std::clamp(alvo * 0.66 / ocupado, 0.01, 1.0) : 1.0;
    rex::gpu::r36s::Ritmo() = e;
    if (n++ % 100 == 50) Say("relogio do jogo a %d%%, placa ocupada %d ms", int(e * 100), int(ocupado));
  }
  auto* c = reinterpret_cast<Chain*>(p->pSwapchains[0]);
  const uint32_t i = p->pImageIndices[0];
  Slot& s = c->s[i];
  g.ResetFences(g.d, 1, &s.fence);
  std::vector<VkPipelineStageFlags> st(p->waitSemaphoreCount, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
  VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.waitSemaphoreCount = p->waitSemaphoreCount;
  si.pWaitSemaphores = p->pWaitSemaphores;
  si.pWaitDstStageMask = st.data();
  si.commandBufferCount = 1;
  si.pCommandBuffers = &s.cb;
  VkResult r;
  {
    std::lock_guard<std::mutex> l(g_queue);
    r = g.QueueSubmit(q, 1, &si, s.fence);
  }
  if (r) {
    Say("present: vkQueueSubmit = %d", r);
    return r;
  }
  {
    std::lock_guard<std::mutex> l(c->m);
    s.busy = true;
    c->fila.push_back(i);
  }
  c->cv.notify_all();
  return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL Submit(VkQueue q, uint32_t n, const VkSubmitInfo* s, VkFence f) {
  // SP_ATRASO: ms a mais por quadro (4 envios), para imitar a placa lenta no PC.
  static const int atraso = std::getenv("SP_ATRASO") ? std::atoi(std::getenv("SP_ATRASO")) : 0;
  static const auto desde = std::chrono::steady_clock::now() +
                            std::chrono::seconds(atraso && std::getenv("SP_ATRASO_DESDE") ? std::atoi(std::getenv("SP_ATRASO_DESDE")) : 0);
  if (atraso && std::chrono::steady_clock::now() >= desde) {
    std::this_thread::sleep_for(std::chrono::milliseconds(atraso / 4));
  }
  std::lock_guard<std::mutex> l(g_queue);
  g_last_queue = q;
  const VkResult r = rastro::On() ? rastro::Envia(q, n, s, f) : g.QueueSubmit(q, n, s, f);
  static int avisos;
  if (r && avisos++ < 5) Say("vkQueueSubmit = %d", r);
  return r;
}
VKAPI_ATTR void VKAPI_CALL GetQueue(VkDevice d, uint32_t f, uint32_t i, VkQueue* q) {
  reinterpret_cast<PFN_vkGetDeviceQueue>(g_gdpa(d, "vkGetDeviceQueue"))(d, f, i, q);
  std::lock_guard<std::mutex> l(g_queue);
  if (!g_last_queue) g_last_queue = *q;
}
VKAPI_ATTR VkResult VKAPI_CALL WaitIdle(VkQueue q) {
  std::lock_guard<std::mutex> l(g_queue);
  return g.QueueWaitIdle(q);
}
VKAPI_ATTR VkResult VKAPI_CALL RenderPass(VkDevice d, const VkRenderPassCreateInfo* ci,
                                          const VkAllocationCallbacks* al, VkRenderPass* o) {
  VkRenderPassCreateInfo c = *ci;
  std::vector<VkAttachmentDescription> a(c.pAttachments, c.pAttachments + c.attachmentCount);
  for (auto& x : a) {
    if (x.finalLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
      x.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
  }
  c.pAttachments = a.data();
  const VkResult r = g.CreateRenderPass(d, &c, al, o);
  if (!r) {
    rastro::RPasse(*o, &c);
    bool prof = c.subpassCount != 1;
    for (uint32_t i = 0; i < c.subpassCount; ++i) {
      const auto* z = c.pSubpasses[i].pDepthStencilAttachment;
      prof |= z && z->attachment != VK_ATTACHMENT_UNUSED;
    }
    std::lock_guard<std::mutex> l(g_sem_prof_m);
    if (prof) {
      g_sem_prof.erase(*o);
    } else {
      g_sem_prof.insert(*o);
    }
  }
  return r;
}
VKAPI_ATTR VkResult VKAPI_CALL Shader(VkDevice d, const VkShaderModuleCreateInfo* ci,
                                      const VkAllocationCallbacks* al, VkShaderModule* o) {
  static std::atomic<uint32_t> maior{0}, falhas{0};
  uint32_t v = ci->pCode[1], m = maior.load();
  if (v > m && maior.compare_exchange_strong(m, v)) Say("SPIR-V versao %x", v);
  const VkResult r = g.CreateShaderModule(d, ci, al, o);
  if (!r) rastro::Modulo(*o, ci);
  if (r && falhas++ < 10) Say("vkCreateShaderModule = %d (%zu bytes)", r, ci->codeSize);
  return r;
}
// Shaders prontos ficam em SP_CACHE, para a proxima vez abrir mais rapido.
struct Prontos {
  std::mutex m;
  std::condition_variable cv;
  std::thread t;
  VkPipelineCache c = VK_NULL_HANDLE;
  bool fim = false;
  std::atomic<uint32_t> novos{0};
  void Abre() {
    const char* arq = std::getenv("SP_CACHE");
    if (!arq || c) return;
    std::vector<uint8_t> b;
    if (FILE* f = std::fopen(arq, "rb")) {
      uint8_t k[4096];
      while (const size_t l = std::fread(k, 1, sizeof k, f)) b.insert(b.end(), k, k + l);
      std::fclose(f);
    }
    VkPipelineCacheCreateInfo ci = {VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    ci.initialDataSize = b.size();
    ci.pInitialData = b.data();
    VkResult r = g.CreatePipelineCache(g.d, &ci, nullptr, &c);
    if (r && !b.empty()) {
      ci.initialDataSize = 0;
      r = g.CreatePipelineCache(g.d, &ci, nullptr, &c);
    }
    Say("shaders prontos: %zu KB lidos = %d", b.size() >> 10, r);
    if (r) {
      c = VK_NULL_HANDLE;
      return;
    }
    fim = false;
    t = std::thread([this] {
      std::unique_lock<std::mutex> l(m);
      while (!cv.wait_for(l, std::chrono::seconds(5), [this] { return fim; })) Grava();
      Grava();
    });
  }
  void Grava() {
    if (!novos.exchange(0)) return;
    size_t n = 0;
    if (g.GetPipelineCacheData(g.d, c, &n, nullptr) || !n) return;
    std::vector<uint8_t> b(n);
    if (g.GetPipelineCacheData(g.d, c, &n, b.data())) return;
    const std::string arq = std::getenv("SP_CACHE"), tmp = arq + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return;
    const bool ok = std::fwrite(b.data(), 1, n, f) == n;
    if (std::fclose(f) || !ok) return;
#if defined(_WIN32)
    std::remove(arq.c_str());
#endif
    std::rename(tmp.c_str(), arq.c_str());
  }
  void Fecha() {
    if (!c) return;
    {
      std::lock_guard<std::mutex> l(m);
      fim = true;
    }
    cv.notify_all();
    t.join();
    g.DestroyPipelineCache(g.d, c, nullptr);
    c = VK_NULL_HANDLE;
  }
};
// Nunca destruido: o jogo pode sair sem fechar a placa.
Prontos& g_prontos = *new Prontos;
void GravaProntos() {
  if (g_prontos.c) g_prontos.Grava();
}

VKAPI_ATTR void VKAPI_CALL DestroyDev(VkDevice d, const VkAllocationCallbacks* al) {
  g_prontos.Fecha();
  g.DestroyDevice(d, al);
}

struct Tempo {
  const char* tipo;
  std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  void Fim(uint32_t numero, size_t = 0) {
    static std::atomic<uint32_t> soma{0}, avisos{0};
    const auto ms = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - t0).count());
    const uint32_t s = soma += ms;
    if (ms >= 200 && avisos++ < 200) Say("%s %u levou %u ms (soma %u ms)", tipo, numero, ms, s);
  }
};

VKAPI_ATTR VkResult VKAPI_CALL GPipe(VkDevice d, VkPipelineCache pc, uint32_t n,
                                     const VkGraphicsPipelineCreateInfo* ci,
                                     const VkAllocationCallbacks* al, VkPipeline* o) {
  static std::atomic<uint32_t> total{0}, falhas{0};
  Tempo tempo{"pipeline grafico"};
  const VkResult r = g.CreateGraphicsPipelines(d, pc ? pc : g_prontos.c, n, ci, al, o);
  const uint32_t t = ++total;
  tempo.Fim(t);
  ++g_prontos.novos;
  if (r && falhas++ < 10) Say("vkCreateGraphicsPipelines = %d (numero %u)", r, t);
  for (uint32_t i = 0; !r && i < n; ++i) {
    rastro::PipeG(o[i], ci[i]);
    bool pixel = false;
    for (uint32_t j = 0; j < ci[i].stageCount; ++j) {
      pixel |= ci[i].pStages[j].stage == VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    bool sem_prof;
    {
      std::lock_guard<std::mutex> l(g_sem_prof_m);
      sem_prof = g_sem_prof.count(ci[i].renderPass) != 0;
    }
    const bool inutil = !pixel && sem_prof && !g_grava_no_vertice;
    if (inutil) Say("pipeline %u nao escreve nada", t);
    rex::gpu::r36s::ListaInuteis().Marca(reinterpret_cast<uint64_t>(o[i]), inutil);
  }
  Etapa(5);
  if (t % 25 == 1) Say("pipelines graficos: %u", t);
  return r;
}
VKAPI_ATTR VkResult VKAPI_CALL CPipe(VkDevice d, VkPipelineCache pc, uint32_t n,
                                     const VkComputePipelineCreateInfo* ci,
                                     const VkAllocationCallbacks* al, VkPipeline* o) {
  static std::atomic<uint32_t> total{0}, falhas{0};
  const uint32_t t = ++total;
  Say("pipeline de calculo %u: comeco", t);
  Tempo tempo{"pipeline de calculo"};
  const VkResult r = g.CreateComputePipelines(d, pc ? pc : g_prontos.c, n, ci, al, o);
  tempo.Fim(t);
  ++g_prontos.novos;
  for (uint32_t i = 0; !r && i < n; ++i) rastro::PipeC(o[i], ci[i]);
  Etapa(6);
  if (r && falhas++ < 10) Say("vkCreateComputePipelines = %d", r);
  return r;
}
std::mutex g_blocos_m;
std::unordered_map<VkDeviceMemory, uint64_t> g_blocos;
VKAPI_ATTR void VKAPI_CALL Solta(VkDevice d, VkDeviceMemory m, const VkAllocationCallbacks* al) {
  {
    std::lock_guard<std::mutex> trava(g_blocos_m);
    const auto i = g_blocos.find(m);
    if (i != g_blocos.end()) {
      g_mem -= i->second;
      g_blocos.erase(i);
    }
  }
  g.FreeMemory(d, m, al);
}
VKAPI_ATTR VkResult VKAPI_CALL Alloc(VkDevice d, const VkMemoryAllocateInfo* ai,
                                     const VkAllocationCallbacks* al, VkDeviceMemory* o) {
  const VkResult r = g.AllocateMemory(d, ai, al, o);
  const uint64_t t = r ? g_mem.load() : (g_mem += ai->allocationSize);
  if (!r) {
    std::lock_guard<std::mutex> trava(g_blocos_m);
    g_blocos[*o] = ai->allocationSize;
  }
  if (r || ai->allocationSize >= (4u << 20)) {
    Say("memoria: %llu KB = %d (em uso na placa %llu MB)",
        static_cast<unsigned long long>(ai->allocationSize >> 10), r,
        static_cast<unsigned long long>(t >> 20));
  }
  // Quem ocupa a placa: tamanhos e quantidades, a cada 8 MB de mudanca no maior uso.
  static std::atomic<uint64_t> topo{0};
  if (!r && t >= topo.load() + (8u << 20)) {
    topo = t;
    std::map<uint64_t, uint32_t> conta;
    {
      std::lock_guard<std::mutex> trava(g_blocos_m);
      for (const auto& b : g_blocos) ++conta[b.second >> 10];
    }
    std::string l;
    for (auto i = conta.rbegin(); i != conta.rend() && l.size() < 180; ++i) {
      l += " " + std::to_string(i->first) + "x" + std::to_string(i->second);
    }
    Say("placa %llu MB (KB x quantos):%s", static_cast<unsigned long long>(t >> 20), l.c_str());
  }
  return r;
}

// ---- janela da memoria do jogo ----
VkBuffer g_grande = VK_NULL_HANDLE;
bool Encaixa(VkDeviceSize* off, VkDeviceSize* tam, const char* quem) {
  const VkDeviceSize b = rex::gpu::r36s::JanelaBase(), t = rex::gpu::r36s::JanelaTam();
  // Ate onde o jogo ja foi, de 4 em 4 MB: diz quanto falta ou sobra na janela.
  static std::atomic<uint64_t> topo{0};
  const uint64_t fim = *off + (*tam == VK_WHOLE_SIZE ? 0 : *tam);

  uint64_t antes = topo.load(std::memory_order_relaxed);
  while (fim > antes && !topo.compare_exchange_weak(antes, fim)) {
  }
  if (fim > antes && (fim + 0x3FFFFF) >> 22 != (antes + 0x3FFFFF) >> 22) {
    Say("memoria do jogo na placa: chegou a %.1f MB (janela ate %llu)", fim / 1048576.0,
        static_cast<unsigned long long>((b + t) >> 20));
  }
  if (*off >= b && *off - b < t && (*tam == VK_WHOLE_SIZE || *tam <= t - (*off - b))) {
    *off -= b;
    return true;
  }
  static std::atomic<uint32_t> avisos{0};
  if (avisos++ < 40) {
    Say("FORA da janela (%s): %llX + %llX", quem, static_cast<unsigned long long>(*off),
        static_cast<unsigned long long>(*tam));
  }
  return false;
}
VKAPI_ATTR VkResult VKAPI_CALL Buffer(VkDevice d, const VkBufferCreateInfo* ci,
                                      const VkAllocationCallbacks* al, VkBuffer* o) {
  VkBufferCreateInfo c = *ci;
  const bool grande = rex::gpu::r36s::TemJanela() && ci->size == (512u << 20);
  if (grande) c.size = rex::gpu::r36s::JanelaTam();
  const VkResult r = g.CreateBuffer(d, &c, al, o);
  if (grande) {
    g_grande = *o;
    Etapa(3);
    Say("memoria do jogo na placa: %u MB a partir de %u MB = %d", rex::gpu::r36s::JanelaTam() >> 20,
        rex::gpu::r36s::JanelaBase() >> 20, r);
  }
  return r;
}
VKAPI_ATTR void VKAPI_CALL CopyBuffer(VkCommandBuffer cb, VkBuffer a, VkBuffer b, uint32_t n,
                                      const VkBufferCopy* r) {
  if (a != g_grande && b != g_grande) return g.CmdCopyBuffer(cb, a, b, n, r);
  std::vector<VkBufferCopy> v;
  for (uint32_t i = 0; i < n; ++i) {
    VkBufferCopy c = r[i];
    // Um trecho que passa da ponta da janela vai ate a ponta, e nao some inteiro.
    const VkDeviceSize ponta = VkDeviceSize{rex::gpu::r36s::JanelaBase()} + rex::gpu::r36s::JanelaTam();
    const VkDeviceSize la = a == g_grande ? c.srcOffset : b == g_grande ? c.dstOffset : ponta;
    if (la < ponta && c.size > ponta - la) c.size = ponta - la;
    if (a == g_grande && !Encaixa(&c.srcOffset, &c.size, "leitura")) continue;
    if (b == g_grande && !Encaixa(&c.dstOffset, &c.size, "envio")) continue;
    v.push_back(c);
  }
  if (v.empty()) return;
  g.CmdCopyBuffer(cb, a, b, static_cast<uint32_t>(v.size()), v.data());
  rastro::Outro(cb, a == g_grande ? "copia da memoria do jogo" : "copia para a memoria do jogo");
}
VKAPI_ATTR void VKAPI_CALL BindIndex(VkCommandBuffer cb, VkBuffer b, VkDeviceSize o, VkIndexType t) {
  VkDeviceSize tam = 4;
  if (b == g_grande && !Encaixa(&o, &tam, "indices")) o = 0;
  g.CmdBindIndexBuffer(cb, b, o, t);
}
VKAPI_ATTR void VKAPI_CALL Barrier(VkCommandBuffer cb, VkPipelineStageFlags s, VkPipelineStageFlags t,
                                   VkDependencyFlags f, uint32_t nm, const VkMemoryBarrier* m,
                                   uint32_t nb, const VkBufferMemoryBarrier* b, uint32_t ni,
                                   const VkImageMemoryBarrier* i) {
  thread_local std::vector<VkBufferMemoryBarrier> v;
  v.assign(b, b + nb);
  for (auto& x : v) {
    if (x.buffer == g_grande) x.offset = 0, x.size = VK_WHOLE_SIZE;
  }
  g.CmdPipelineBarrier(cb, s, t, f, nm, m, nb, v.data(), ni, i);
}
VKAPI_ATTR void VKAPI_CALL UpdateSets(VkDevice d, uint32_t n, const VkWriteDescriptorSet* w,
                                      uint32_t nc, const VkCopyDescriptorSet* c) {
  std::vector<VkWriteDescriptorSet> v(w, w + n);
  std::vector<std::vector<VkDescriptorBufferInfo>> infos;
  infos.reserve(n);
  for (auto& x : v) {
    if (x.descriptorType != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER || !x.pBufferInfo) continue;
    auto& e = infos.emplace_back(x.pBufferInfo, x.pBufferInfo + x.descriptorCount);
    for (auto& k : e) {
      if (k.buffer != g_grande) continue;
      if (!k.offset && k.range == (512u << 20)) {
        k.range = rex::gpu::r36s::JanelaTam();
      } else if (!Encaixa(&k.offset, &k.range, "textura")) {
        k.offset = 0;
        k.range = std::min<VkDeviceSize>(k.range, rex::gpu::r36s::JanelaTam());
      }
    }
    x.pBufferInfo = e.data();
  }
  g.UpdateDescriptorSets(d, n, v.data(), nc, c);
}

VKAPI_ATTR void VKAPI_CALL MataVista(VkDevice d, VkImageView v, const VkAllocationCallbacks* a) {
  static const auto f = reinterpret_cast<PFN_vkDestroyImageView>(g_gdpa(d, "vkDestroyImageView"));
  ++rex::gpu::r36s::Destruidas();
  f(d, v, a);
}
VKAPI_ATTR void VKAPI_CALL MataAmostrador(VkDevice d, VkSampler v, const VkAllocationCallbacks* a) {
  static const auto f = reinterpret_cast<PFN_vkDestroySampler>(g_gdpa(d, "vkDestroySampler"));
  ++rex::gpu::r36s::Destruidas();
  f(d, v, a);
}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL Gdpa(VkDevice d, const char* n) {
#define R(name, fn) \
  if (!std::strcmp(n, name)) return reinterpret_cast<PFN_vkVoidFunction>(fn);
  R("vkCreateSwapchainKHR", CreateSwapchain)
  R("vkDestroySwapchainKHR", DestroySwapchain)
  R("vkGetSwapchainImagesKHR", GetImages)
  R("vkAcquireNextImageKHR", Acquire)
  R("vkQueuePresentKHR", Present)
  R("vkGetDeviceQueue", GetQueue)
  R("vkQueueSubmit", Submit)
  R("vkQueueWaitIdle", WaitIdle)
  R("vkCreateRenderPass", RenderPass)
  R("vkCreateShaderModule", Shader)
  R("vkCreateGraphicsPipelines", GPipe)
  R("vkCreateComputePipelines", CPipe)
  R("vkAllocateMemory", Alloc)
  R("vkFreeMemory", Solta)
  if (rex::gpu::r36s::Reusa()) {
    R("vkDestroyImageView", MataVista)
    R("vkDestroySampler", MataAmostrador)
  }
  R("vkDestroyDevice", DestroyDev)
  if (rastro::On()) {
    R("vkBeginCommandBuffer", rastro::Begin)
    R("vkCmdBindPipeline", rastro::BindPipe)
    R("vkCmdBeginRenderPass", rastro::BeginRP)
    R("vkCmdEndRenderPass", rastro::EndRP)
    R("vkCmdDraw", rastro::Draw)
    R("vkCmdDrawIndexed", rastro::DrawI)
    R("vkCmdDispatch", rastro::Disp)
    R("vkCmdCopyBufferToImage", rastro::CopyBI)
    R("vkCmdCopyImage", rastro::CopyII)
    R("vkCmdClearColorImage", rastro::ClearImg)
    R("vkCmdBeginQuery", rastro::BeginQ)
    R("vkCmdEndQuery", rastro::EndQ)
    R("vkCreateImage", rastro::Image)
  }
  if (rex::gpu::r36s::TemJanela()) {
    R("vkCreateBuffer", Buffer)
    R("vkCmdCopyBuffer", CopyBuffer)
    R("vkCmdBindIndexBuffer", BindIndex)
    R("vkCmdPipelineBarrier", Barrier)
    R("vkUpdateDescriptorSets", UpdateSets)
  }
  const PFN_vkVoidFunction f = g_gdpa(d, n);
  if (!f) Say("funcao ausente no driver: %s", n);
  return f;
}

VKAPI_ATTR VkResult VKAPI_CALL CreateDevice(VkPhysicalDevice p, const VkDeviceCreateInfo* ci,
                                            const VkAllocationCallbacks* al, VkDevice* out) {
  g_phys = p;
  VkDeviceCreateInfo c = *ci;
  std::vector<const char*> e;
  for (uint32_t i = 0; i < c.enabledExtensionCount; ++i) {
    if (!IsOurs(c.ppEnabledExtensionNames[i])) e.push_back(c.ppEnabledExtensionNames[i]);
  }
  c.enabledExtensionCount = static_cast<uint32_t>(e.size());
  c.ppEnabledExtensionNames = e.data();
  VkPhysicalDeviceFeatures f = {};
  if (c.pEnabledFeatures) {
    f = *c.pEnabledFeatures;
    if (g_fake_stores) f.vertexPipelineStoresAndAtomics = VK_FALSE;
    g_grava_no_vertice = f.vertexPipelineStoresAndAtomics;
    c.pEnabledFeatures = &f;
  }
  const VkResult r = Inst<PFN_vkCreateDevice>("vkCreateDevice")(p, &c, al, out);
  Say("vkCreateDevice = %d (extensoes %zu, simulado %d)", r, e.size(), Sim());
  if (r) return r;
  g.d = *out;
  g_gdpa = Inst<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr");
#define F(n) g.n = reinterpret_cast<PFN_vk##n>(g_gdpa(g.d, "vk" #n));
  ALL
#undef F
  g_prontos.Abre();
  rastro::Abre();
  Etapa(2);
  return r;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL Gipa(VkInstance i, const char* n) {
  if (!std::strcmp(n, "vkEnumerateInstanceVersion")) return nullptr;
  R("vkEnumerateInstanceExtensionProperties", EnumInstExt)
  R("vkCreateInstance", CreateInstance)
  R("vkCreateXcbSurfaceKHR", CreateSurface)
  R("vkCreateWin32SurfaceKHR", CreateSurface)
  R("vkDestroySurfaceKHR", DestroySurface)
  R("vkGetPhysicalDeviceWin32PresentationSupportKHR", WinSupport)
  R("vkGetPhysicalDeviceSurfaceSupportKHR", SurfSupport)
  R("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", SurfCaps)
  R("vkGetPhysicalDeviceSurfaceFormatsKHR", SurfFormats)
  R("vkGetPhysicalDeviceSurfacePresentModesKHR", SurfModes)
  R("vkEnumerateDeviceExtensionProperties", EnumDevExt)
  R("vkGetPhysicalDeviceFeatures", Features)
  R("vkGetPhysicalDeviceProperties", Props)
  R("vkGetPhysicalDeviceFormatProperties", Formats)
  R("vkCreateDevice", CreateDevice)
  R("vkGetDeviceProcAddr", Gdpa)
  const PFN_vkVoidFunction f = g_gipa(i, n);
  if (!f) Say("funcao ausente na instancia: %s", n);
  return f;
}

}  // namespace
#include "gpu/xenos/host/vulkan/r36s_amostra.inc"

PFN_vkGetInstanceProcAddr Wrap(PFN_vkGetInstanceProcAddr real) {
#if !defined(__linux__)
  if (!Sim()) return real;
#endif
  if (!real) return real;
  g_gipa = real;
  Say("camada do R36S ligada");
  Etapa(0);
  return Gipa;
}

extern "C" SP_EXPORTA int sp_camera_nivel() { return g_camera.load(std::memory_order_relaxed); }

}  // namespace rex::gpu::vulkan::r36s
