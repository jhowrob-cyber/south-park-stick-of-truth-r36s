// SP_GRUPO: junta desenhos seguidos do cenario num so. O jogo pinta a cena com centenas de formas
// pequenas, e cada uma custa caro no processador do R36S. Aqui o processador poe os pontos no lugar
// e a placa recebe um desenho so, com ate 4 imagens. A ordem da pintura nao muda.
#include "xenos/shader/texture_fetch_field.h"
namespace rex::gpu::vulkan {
namespace {
// Poe no lugar os pontos de uma forma comum: posicao em dois inteiros curtos e cores de 4 bytes.
struct JuntaCru {
  f32 x[3], y[3], uv[4][3];
  u32 passo, d2, fixo, cor_ou, borda_ou, meio_ou;
  bool cor2, borda2, meio2;
  u64 mul, som;
};
template <u32 kImagens>
void JuntaPontos(f32* __restrict s, const u32* __restrict m, const u16* __restrict usados, u32 n,
                 const JuntaCru& fonte) {
  const JuntaCru k = fonte;
  for (u32 i = 0; i < n; ++i, s += 12) {
    const u32* p = m + (usados ? u32(usados[i]) : i) * k.passo;
    const u32 q = xenos::GPUSwap(p[0], xenos::Endian::k8in32);
    const f32 x = f32(i16(q >> 16)), y = f32(i16(q));
    const u32 a = xenos::GPUSwap(p[1], xenos::Endian::k8in32);
    const u32 b = xenos::GPUSwap(p[k.d2], xenos::Endian::k8in32);
    const f32 px = x * k.x[0] + y * k.x[1] + k.x[2], py = x * k.y[0] + y * k.y[1] + k.y[2];
    f32 u[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    for (u32 l = 0; l < kImagens * 2; ++l) u[l] = x * k.uv[l][0] + y * k.uv[l][1] + k.uv[l][2];
    const u32 c = k.cor2 ? b : a;
    const u32 cor = ((c >> 16 & 0xFF) | (c & 0xFF00FF00) | (c & 0xFF) << 16) | k.cor_ou;
    const u32 borda = ((k.borda2 ? b : a) & 0xFF) | k.borda_ou;
    const u32 meio = ((k.meio2 ? b : a) >> 16 & 0xFF);
    const u32 resto = borda | (k.meio_ou < 256 ? k.meio_ou : meio) << 8 | k.fixo;
    s[0] = px, s[1] = py;
    std::memcpy(s + 2, u, 16);
    std::memcpy(s + 6, &cor, 4);
    std::memcpy(s + 7, &resto, 4);
    std::memcpy(s + 8, &k.mul, 8);
    std::memcpy(s + 10, &k.som, 8);
  }
}
enum : u8 { kNada, kU0, kU1, kD1, kD2, kMul, kSom, kUv };
struct JuntaV {
  u64 marca;
  // passo em dwords; conta: de qual cor sai o numero da peca (1 ou 2), 0 se nao ha pecas, ou 3 se o
  // desenho repete a mesma forma e a lista de indices vem num segundo buffer.
  u8 passo, conta;
  bool real;        // posicao em float2 e imagem em float2
  u8 o[5];
};
constexpr JuntaV kJuntaV[] = {
    {0x8CD98749074DD9C9ull, 2, 0, false, {kU0, kD1, kMul, kSom}},
    {0xE84E908B6B5690D6ull, 3, 0, false, {kD2, kD1}},
    {0x50C39444FF8E7A00ull, 2, 0, false, {kU0, kD1}},
    {0x8EF09771B64653CBull, 2, 0, false, {kU0, kU1, kD1}},
    {0xD526491069B30474ull, 3, 0, false, {kD2, kMul, kSom, kD1}},
    {0x42207FE7D8F2FEF1ull, 2, 0, false, {kU0, kU1, kD1, kMul, kSom}},
    {0x0B7BC4F3594B1D0Aull, 3, 2, false, {kD2, kD1}},
    {0x65C3F6E9F93243BAull, 3, 0, false, {kU0, kD2, kD1}},
    {0x40CA15717B9896BBull, 2, 1, false, {kU0, kD1, kMul, kSom}},
    {0xB622B868AA9DD926ull, 3, 2, false, {kD2, kMul, kSom, kD1}},
    {0xED16522B37E86958ull, 2, 1, false, {kU0, kD1}},
    {0x16DDE1CE18C711C0ull, 3, 0, false, {kU0, kD2, kMul, kSom, kD1}},
    {0xD75560C7F5A3BECEull, 6, 2, true, {kUv, kMul, kSom, kD1}},
    {0x85F300A5720CEA34ull, 6, 2, true, {kUv, kD1}},
    {0x3E4A4683B394E2E9ull, 2, 3, false, {kU0, kD1, kMul, kSom}},
    {0x6BB09EA79639623Aull, 3, 3, false, {kD2, kMul, kSom, kD1}},
    {0x1B7DCCD3D476EDDAull, 3, 3, false, {kD2, kD1}},
    {0xFBB613B0B8C2F7BEull, 2, 3, false, {kU0, kD1}},
    {0x0EFBA1107704EC1Full, 3, 3, false, {kU0, kD2, kD1}},
    {0x94915A35CCA9576Dull, 2, 3, false, {kU0, kU1, kD1}},
    {0x59C0504AC3016BD3ull, 2, 3, false, {kU0, kU1, kD1, kMul, kSom}},
    {0x944D7CDC00000000ull, 5, 0, true, {kUv, kD1}},
};
// Registradores de entrada de cada sombreador de cor; 9 quer dizer que ele nao usa.
struct JuntaP {
  u64 marca;
  u8 imagens, cor, borda, meio, mul, som;
  bool texto;
};
constexpr JuntaP kJuntaP[] = {
    {0x1C41C487460BB5F3ull, 0, 1, 0, 9, 9, 9, false}, {0x681014D442655CADull, 0, 3, 0, 9, 1, 2, false},
    {0x3C2CF50C570F2738ull, 1, 9, 1, 9, 9, 9, false}, {0x3E730E4ABF277AD3ull, 1, 9, 1, 9, 2, 3, false},
    {0x3D646F7B6244F9AAull, 2, 9, 2, 2, 9, 9, false}, {0xD0B21B1C8F1D9CB6ull, 2, 9, 2, 2, 3, 4, false},
    {0x4589DC88A7BD3036ull, 1, 2, 1, 1, 9, 9, false}, {0xB98BDBF9482ED0C1ull, 1, 4, 1, 1, 2, 3, false},
    {0xB59CC837361400E6ull, 1, 1, 9, 9, 9, 9, true},
};
constexpr u16 kJuntaRegs[] = {0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2005, 0x200E, 0x200F, 0x2080,
                              0x2081, 0x2082, 0x2104, 0x2105, 0x2106, 0x2107, 0x2108, 0x210C, 0x210D,
                              0x210F, 0x2110, 0x2111, 0x2112, 0x2113, 0x2114, 0x2200, 0x2201, 0x2202,
                              0x2204, 0x2205, 0x2206, 0x2208, 0x2302, 0x2380, 0x2381, 0x2382, 0x2383};
constexpr u32 kJuntaRegsN = sizeof(kJuntaRegs) / sizeof(kJuntaRegs[0]);
struct JuntaPonto {
  f32 x, y, uv[4];
  u32 cor, resto;  // resto: borda, mistura, imagem 0, imagem 1
  u16 mul[4], som[4];
};
static_assert(sizeof(JuntaPonto) == 48);
u16 JuntaMeio(f32 f) {
  const u32 b = std::bit_cast<u32>(f), s = b >> 16 & 0x8000;
  const i32 e = i32(b >> 23 & 0xFF) - 112;
  if (e >= 31) return u16(s | 0x7BFF);
  if (e <= 0) return u16(e < -10 ? s : s | (((b & 0x7FFFFF) | 0x800000) >> (14 - e)));
  return u16(std::min<u32>((s | u32(e) << 10 | (b >> 13 & 0x3FF)) + (b >> 12 & 1), s | 0x7BFF));
}
constexpr const char* kJuntaVs = R"(#version 450
layout(location=0) in vec2 p; layout(location=1) in vec4 uv; layout(location=2) in vec4 c;
layout(location=3) in vec4 m; layout(location=4) in vec4 mu; layout(location=5) in vec4 so;
layout(location=0) out vec4 ouv; layout(location=1) out mediump vec4 oc;
layout(location=2) out mediump vec2 om; layout(location=3) flat out mediump ivec2 oi;
layout(location=4) flat out mediump vec4 omu; layout(location=5) flat out mediump vec4 oso;
out gl_PerVertex { vec4 gl_Position; };
void main() {
  gl_Position = vec4(p, 0.0, 1.0);
  ouv = uv; oc = c; om = m.xy; oi = ivec2(m.zw * 255.0 + 0.5); omu = mu; oso = so;
})";
constexpr const char* kJuntaFsCor = R"(#version 450
layout(location=1) in mediump vec4 c; layout(location=2) in mediump vec2 m;
layout(location=4) flat in mediump vec4 mu; layout(location=5) flat in mediump vec4 so;
layout(location=0) out mediump vec4 o;
void main() { mediump vec4 r = c * mu + so; r.a *= m.x; o = r; })";
// A leitura escolhe a imagem partindo a lista ao meio, para poucas comparacoes por ponto.
std::string JuntaEscolhe(u32 a, u32 b) {
  if (a + 1 == b) return std::format("return texture(sampler2DArray(t{0}, s{0}), p);\n", a);
  const u32 m = (a + b) / 2;
  return std::format("if (q < {}) {{ {} }} else {{ {} }}\n", m, JuntaEscolhe(a, m), JuntaEscolhe(m, b));
}
std::string JuntaFs(u32 vagas) {
  std::string s = "#version 450\n";
  for (u32 i = 0; i < vagas; ++i) {
    s += std::format("layout(set=0, binding={}) uniform mediump texture2DArray t{};\n", i, i);
    s += std::format("layout(set=0, binding={}) uniform sampler s{};\n", vagas + i, i);
  }
  s += R"(layout(location=0) in vec4 uv; layout(location=1) in mediump vec4 c;
layout(location=2) in mediump vec2 m; layout(location=3) flat in mediump ivec2 i;
layout(location=4) flat in mediump vec4 mu; layout(location=5) flat in mediump vec4 so;
layout(location=0) out mediump vec4 o;
mediump vec4 le(mediump int q, vec2 u) {
  vec3 p = vec3(u + 1.5 / 1024.0 / 1280.0, 0.0);
)";
  s += JuntaEscolhe(0, vagas);
  s += R"(}
void main() {
  mediump vec4 r = c;
  if (i.y < 14) r = le(i.y, uv.zw);
  if (i.x < 14) {
    mediump vec4 a = le(i.x, uv.xy);
    if (i.y == 14) r.a *= a.a; else r = mix(r, a, m.y);
  }
  r = r * mu + so;
  r.a *= m.x;
  o = r;
})";
  return s;
}
}  // namespace

// Lista que cresce sem zerar o espaco novo.
template <typename T>
struct JuntaLista {
  std::unique_ptr<T[]> d;
  size_t n = 0, cabe = 0;
  size_t size() const { return n; }
  T* data() { return d.get(); }
  T& operator[](size_t i) { return d[i]; }
  void clear() { n = 0; }
  void resize(size_t q) {
    if (q > cabe) {
      const size_t c = std::max(q, cabe + cabe / 2 + 1024);
      std::unique_ptr<T[]> maior(new T[c]);
      if (n) std::memcpy(maior.get(), d.get(), n * sizeof(T));
      d = std::move(maior);
      cabe = c;
    }
    n = q;
  }
};
struct R36sJunta {
  bool ligada = false, aberta = false;
  u32 regs[kJuntaRegsN] = {};
  bool dobra = false;
  f32 escala[2] = {}, desvio[2] = {};
  VkRenderPass passe = VK_NULL_HANDLE;
  const VulkanRenderTargetCache::Framebuffer* tela = nullptr;
  u64 chave_pipeline = 0;
  struct Vaga {
    u32 dados[6];
    u32 filtro;
    VkImageView vista;
    VkSampler amostra;
  } vagas[8];
  u32 cabem = 4;  // quantas imagens por grupo
  u32 vagas_n = 0, desenhos = 0;
  JuntaLista<JuntaPonto> pontos;
  JuntaLista<u16> indices;
  std::unordered_set<u64> vistos;
  std::unordered_map<u64, VkPipeline> pipelines;
  VkShaderModule modulos[3] = {};
  VkPipelineLayout layout = VK_NULL_HANDLE;
  VkDescriptorSetLayout imagens = VK_NULL_HANDLE;
  std::unique_ptr<gpu::vulkan::VulkanUploadBufferPool> memoria;
  u32 conta[8] = {};  // juntados, grupos, sozinhos, por estado, por imagem, por tamanho, outros
  std::unordered_map<u64, u32> recusados;  // so com SP_CONFERE
  // Do desenho que esta sendo visto.
  const JuntaV* v = nullptr;
  const JuntaP* p = nullptr;
  const u8* m_indices = nullptr;
  const u32* m_pontos = nullptr;
  u32 menor = 0, faixa = 0;
  // Quando a forma usa poucos pontos de uma lista grande: quais sao, e o lugar novo de cada um.
  std::vector<u16> usados, lugar;
  u32 salto = 0;  // de quantas em quantas constantes comeca cada repeticao
  u32 vezes = 1;  // quantas vezes a forma se repete neste desenho
  xenos::Endian ordem = xenos::Endian::kNone;
};

void VulkanCommandProcessor::R36sJuntaComeca() {
  if (!rex::gpu::r36s::LeMb("SP_GRUPO", 0) || !rex::gpu::r36s::Rapido(32) ||
      render_target_cache_->GetPath() != RenderTargetCache::Path::kHostRenderTargets) {
    return;
  }
  const gpu::vulkan::VulkanDevice* const d = GetVulkanDevice();
  const gpu::vulkan::VulkanDevice::Functions& dfn = d->GetFunctions();
  auto* j = new R36sJunta;
  r36s_junta_ = j;
  j->cabem = std::clamp(rex::gpu::r36s::LeMb("SP_GRUPO", 0), 2u, 8u);
  const std::string fontes[] = {kJuntaVs, JuntaFs(j->cabem), kJuntaFsCor};
  for (u32 i = 0; i < 3; ++i) {
    std::vector<u32> spirv;
    std::string erro;
    if (!CompileGLSLToSPIRV(i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT, fontes[i],
                            spirv, erro)) {
      std::printf("[r36s] grupos desligados: %s\n", erro.c_str());
      return;
    }
    VkShaderModuleCreateInfo c = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    c.codeSize = spirv.size() * 4;
    c.pCode = spirv.data();
    if (dfn.vkCreateShaderModule(d->GetDevice(), &c, nullptr, &j->modulos[i]) != VK_SUCCESS) return;
  }
  j->imagens = GetTextureDescriptorSetLayout(false, j->cabem, j->cabem);
  if (j->imagens == VK_NULL_HANDLE) return;
  VkPipelineLayoutCreateInfo l = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
  l.setLayoutCount = 1;
  l.pSetLayouts = &j->imagens;
  if (dfn.vkCreatePipelineLayout(d->GetDevice(), &l, nullptr, &j->layout) != VK_SUCCESS) return;
  j->memoria = std::make_unique<gpu::vulkan::VulkanUploadBufferPool>(
      d, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, 1024 * 1024);
  j->ligada = true;
  std::printf("[r36s] grupos ligados, %u imagens em cada\n", j->cabem);
}

void VulkanCommandProcessor::R36sJuntaTermina() {
  R36sJunta* j = std::exchange(r36s_junta_, nullptr);
  if (!j) return;
  const gpu::vulkan::VulkanDevice* const d = GetVulkanDevice();
  const gpu::vulkan::VulkanDevice::Functions& dfn = d->GetFunctions();
  for (const auto& [k, p] : j->pipelines) dfn.vkDestroyPipeline(d->GetDevice(), p, nullptr);
  for (VkShaderModule m : j->modulos) {
    if (m != VK_NULL_HANDLE) dfn.vkDestroyShaderModule(d->GetDevice(), m, nullptr);
  }
  if (j->layout != VK_NULL_HANDLE) dfn.vkDestroyPipelineLayout(d->GetDevice(), j->layout, nullptr);
  delete j;
}

bool VulkanCommandProcessor::R36sJuntaPendente() const {
  return r36s_junta_ && r36s_junta_->aberta;
}

void VulkanCommandProcessor::R36sJuntaQuadro() {
  if (!r36s_junta_) return;
  R36sJuntaSolta();
  if (frame_current_ % 1800) return;
  R36sJunta& j = *r36s_junta_;
  std::printf("[r36s] grupos: %u desenhos em %u, %u sozinhos; fechou por estado %u, imagem %u, tamanho %u; %u tipos de pintura\n",
              j.conta[0], j.conta[1], j.conta[2], j.conta[3], j.conta[4], j.conta[5],
              u32(j.pipelines.size()));
  std::memset(j.conta, 0, sizeof j.conta);
  for (const auto& [h, n] : j.recusados) {
    std::printf("[r36s] recusado %016llx %u\n", static_cast<unsigned long long>(h), n);
  }
  j.recusados.clear();
}

// 0: desenha do jeito comum. 1: ja entrou no grupo aberto. 2: pode abrir um grupo.
int VulkanCommandProcessor::R36sJuntaTenta(xenos::PrimitiveType prim, u32 n, const IndexBuffer* ib,
                                           const VulkanShader* vs, const VulkanShader* ps) {
  if (!r36s_junta_ || !r36s_junta_->ligada) return 0;
  R36sJunta& j = *r36s_junta_;
  const xenos::RegisterFile& regs = *register_file_;
  static const bool confere = std::getenv("SP_CONFERE") != nullptr;
  const auto recusa = [&](u64 porque) {
    R36sJuntaSolta();
    ++j.conta[2];
    if (confere) ++j.recusados[porque];
    return 0;
  };
  if (prim != xenos::PrimitiveType::kTriangleList || !ps || !n || n % 3 || active_occlusion_query_.valid) {
    return recusa(ps ? 1 : 2);
  }
  j.v = nullptr, j.p = nullptr;
  const u64 hv = vs->GetUcodeDataHash(), hp = ps->GetUcodeDataHash();
  for (const JuntaV& v : kJuntaV) {
    if (v.marca == hv || (!(v.marca & 0xFFFFFFFF) && v.marca >> 32 == hv >> 32)) j.v = &v;
  }
  for (const JuntaP& p : kJuntaP) {
    if (p.marca == hp) j.p = &p;
  }
  if (!j.v) return recusa(hv);
  if (!j.p) return recusa(hp);
  const JuntaV& v = *j.v;
  const JuntaP& p = *j.p;
  const bool repete = v.conta == 3;
  if (repete ? ib != nullptr
             : !ib || !ib->immediate_indices.empty() || ib->format != xenos::IndexFormat::kInt16) {
    return recusa(3);
  }
  const auto tipo = [&v](u8 r) { return r < 5 ? v.o[r] : u8(kNada); };
  const auto cor = [](u8 t) { return t == kD1 || t == kD2; };
  const auto ponto = [&](u8 r) { const u8 t = tipo(r); return t == kU0 || t == kU1 || t == kUv; };
  if ((p.cor != 9 && !cor(tipo(p.cor))) || (p.borda != 9 && !cor(tipo(p.borda))) ||
      (p.meio != 9 && !cor(tipo(p.meio))) || (p.mul != 9 && tipo(p.mul) != kMul) ||
      (p.som != 9 && tipo(p.som) != kSom) || (p.imagens > 0 && !ponto(0)) || (p.imagens > 1 && !ponto(1))) {
    return recusa(hv ^ hp);
  }
  const u32 prof = regs[0x2200], alvo = regs[0x2001], modo = regs[0x2205];
  if ((prof & 2 && (prof & 4 || (prof >> 4 & 7) != 7)) || (alvo >> 16 & 0xF) || (alvo >> 20 & 0x3F) ||
      (regs[0x2202] & 0x18) || (regs[0x2204] & 0x3F) || regs[0x2102] || (regs[0x2104] & ~0xFu) ||
      (modo >> 21 & 1)) {
    return recusa(4);
  }
  // Os indices, e a faixa de pontos que eles usam.
  xenos::VertexFetch f, lista;
  {
    u32 achados = 0;
    const u32* bits = vs->GetConstantRegisterMap().vertex_fetch_bitmap;
    for (u32 w = 0; w < 3; ++w) {
      for (u32 resta = bits[w]; resta && achados < 2; resta &= resta - 1) {
        // O jogo numera de tras para frente: o segundo buffer fica na posicao menor.
        (achados++ == (repete ? 1u : 0u) ? f : lista) = regs.GetVertexFetch(w * 32 + std::countr_zero(resta));
      }
    }
    if (achados != (repete ? 2u : 1u)) return recusa(11);
  }
  const u32 total = n;
  j.vezes = 1;
  if (repete) {
    const f32 cada = std::bit_cast<f32>(u32(regs[0x4000 + 241 * 4 + 3]));
    if (!(cada >= 3.0f && cada <= f32(n)) || cada != std::floor(cada) || n % u32(cada) || u32(cada) % 3 ||
        lista.endian != xenos::Endian::k8in32 || u32(cada) > u32(lista.size) * 2) {
      return recusa(12);
    }
    const f32 salto = std::bit_cast<f32>(u32(regs[0x4000 + 254 * 4 + 2]));
    j.salto = salto >= 1.0f && salto <= 32.0f ? u32(salto) : 0;
    if (f32(j.salto) != salto ||
        std::bit_cast<f32>(u32(regs[0x4000 + 254 * 4])) != 0.5f) {
      return recusa(13);
    }
    j.vezes = n / u32(cada);
    n = u32(cada);
    j.m_indices = GetPhysicalForRead<u8>(physical_memory_, u32(lista.address) << 2, n * 2);
    j.ordem = xenos::Endian::k8in16;
  } else {
    j.m_indices = GetPhysicalForRead<u8>(physical_memory_, ib->guest_base, n * 2);
    j.ordem = ib->endianness;
  }
  if (!j.m_indices) return recusa(5);
  u32 a = 0xFFFF, b = 0;
  const u16* mi = reinterpret_cast<const u16*>(j.m_indices);
  if (j.ordem == xenos::Endian::k8in16) {
    u16 c = 0xFFFF, d = 0;
    for (u32 i = 0; i < n; ++i) {
      const u16 q = u16(mi[i] << 8 | mi[i] >> 8);
      c = q < c ? q : c, d = q > d ? q : d;
    }
    a = c, b = d;
  } else {
    for (u32 i = 0; i < n; ++i) {
      const u32 q = xenos::GPUSwap(mi[i], j.ordem);
      a = std::min(a, q), b = std::max(b, q);
    }
  }
  j.menor = a, j.faixa = b - a + 1;
  if (f.endian != xenos::Endian::k8in32 || (b + 1) * v.passo > u32(f.size)) return recusa(7);
  j.m_pontos = GetPhysicalForRead<u32>(physical_memory_, (u32(f.address) + a * v.passo) << 2,
                                       j.faixa * v.passo * 4);
  if (!j.m_pontos) return recusa(8);
  if (!v.conta) {
    const auto c = [&](u32 i) { return std::bit_cast<f32>(u32(regs[0x4000 + 16 + i])); };
    if (c(0) != 0.0f || c(1) != 0.0f || c(3) != 1.0f) return recusa(9);
  }
  j.usados.clear();
  if (j.faixa > n) {
    j.lugar.assign(j.faixa, 0xFFFF);
    for (u32 i = 0; i < n; ++i) {
      u16& onde = j.lugar[xenos::GPUSwap(mi[i], j.ordem) - a];
      if (onde == 0xFFFF) {
        onde = u16(j.usados.size());
        j.usados.push_back(u16(xenos::GPUSwap(mi[i], j.ordem) - a));
      }
    }
    j.faixa = u32(j.usados.size());
  }
  if (!j.aberta) return 2;
  bool igual = j.dobra == r36s_dobra_;
  for (u32 i = 0; igual && i < kJuntaRegsN; ++i) igual = j.regs[i] == regs[kJuntaRegs[i]];
  if (!igual || !j.vistos.count(hp)) {
    ++j.conta[3];
    R36sJuntaSolta();
    return 2;
  }
  const u32 limite = rex::gpu::r36s::Vertices();
  const u32 novos = j.faixa * j.vezes;
  if (j.pontos.size() + novos > 65535 ||
      (limite && rex::gpu::r36s::Peso(r36s_vertices_ + u32(j.indices.size()) + total,
                                      r36s_envio_.faixa + u32(j.pontos.size()) + novos) +
                         rex::gpu::r36s::PesoEtapas(r36s_envio_.passes + !in_render_pass_) > limite)) {
    ++j.conta[5];
    R36sJuntaSolta();
    return 2;
  }
  const int r = R36sJuntaPoe(total, vs, ps);
  if (r == 1) return 1;
  R36sJuntaSolta();
  if (r == 2) {
    ++j.conta[4];
    return 2;
  }
  return recusa(10);
}

// 0: nao serve. 1: entrou. 2: faltou vaga para as imagens.
int VulkanCommandProcessor::R36sJuntaPoe(u32 n, const VulkanShader* vs, const VulkanShader* ps) {
  R36sJunta& j = *r36s_junta_;
  const JuntaV& v = *j.v;
  const JuntaP& p = *j.p;
  const xenos::RegisterFile& regs = *register_file_;
  u32 usa[2] = {15, 15};
  for (u32 k = 0; k < p.imagens; ++k) {
    const auto& amostras = ps->GetSamplerBindingsAfterTranslation();
    const VulkanShader::SamplerBinding* s = nullptr;
    for (const auto& q : amostras) {
      if (q.fetch_constant == k) s = &q;
    }
    if (!s) return 0;
    const xenos::TextureFetch t = regs.GetTextureFetch(k);
    const u32 filtro = u32(s->mag_filter) | u32(s->min_filter) << 4 | u32(s->mip_filter) << 8 |
                       u32(s->aniso_filter) << 12;
    static_assert(sizeof t == 24);
    u32 q = 0;
    while (q < j.vagas_n && (j.vagas[q].filtro != filtro || std::memcmp(j.vagas[q].dados, &t, 24))) ++q;
    if (q == j.vagas_n) {
      if (q == j.cabem) return 2;
      if (xenos::SwizzleSigns(t) || t.num_format || t.exp_adjust || t.lod_bias < -128 ||
          t.lod_bias > 127 || (t.dword_0 & fetch::GetTextureCoordinateClampBits(2)) ||
          t.dimension != xenos::DataDimension::k2DOrStacked) {
        return 0;
      }
      const u64 envio = GetCurrentSubmission();
      texture_cache_->RequestTextures(ps->GetUsedTextureMaskAfterTranslation(),
                                      ps->GetForcedFilteringTextureMaskAfterTranslation());
      if (!submission_open_ || GetCurrentSubmission() != envio) return 2;
      R36sJunta::Vaga& g = j.vagas[q];
      std::memcpy(g.dados, &t, 24);
      g.filtro = filtro;
      g.vista = texture_cache_->GetActiveBindingOrNullImageView(k, xenos::FetchOpDimension::k2D, false);
      bool cheio = false;
      g.amostra = texture_cache_->UseSampler(texture_cache_->GetSamplerParameters(*s, true), cheio);
      if (g.vista == VK_NULL_HANDLE || g.amostra == VK_NULL_HANDLE) return 0;
      ++j.vagas_n;
    }
    usa[k] = q;
  }
  if (p.texto) usa[1] = 14;

  const auto c = [&](u32 i) { return std::bit_cast<f32>(u32(regs[0x4000 + i])); };
  struct Conta { f32 x[3], y[3], uv[4][3]; } k = {};
  u16 mul[4] = {0x3C00, 0x3C00, 0x3C00, 0x3C00}, som[4] = {};
  const auto prepara = [&](u32 b) {
    if (b + 11 > 256) return false;
    // A posicao sai em (x, y, 0, 1): so as colunas x, y e w contam.
    const auto linha = [&](u32 l, u32 q) { return c((b + l) * 4 + q); };
    if (linha(4, 0) != 0.0f || linha(4, 1) != 0.0f || linha(4, 3) != 1.0f) return false;
    static constexpr u32 kCol[3] = {0, 1, 3};
    for (u32 q = 0; q < 3; ++q) {
      k.x[q] = linha(1, kCol[q]) * j.escala[0] + (q == 2 ? j.desvio[0] : 0.0f);
      k.y[q] = linha(2, kCol[q]) * j.escala[1] + (q == 2 ? j.desvio[1] : 0.0f);
      for (u32 l = 0; l < 4; ++l) k.uv[l][q] = linha(7 + l, kCol[q]);
    }
    for (u32 q = 0; q < 4; ++q) {
      if (p.mul != 9) mul[q] = JuntaMeio(linha(5, q));
      if (p.som != 9) som[q] = JuntaMeio(linha(6, q));
    }
    return true;
  };
  if (!v.conta && !prepara(0)) return 0;
  if (j.vezes > 80) return 0;
  const size_t antes = j.pontos.size();
  j.pontos.resize(antes + j.faixa * j.vezes);
  JuntaPonto* s = j.pontos.data() + antes;
  const auto troca = [](u32 x) { return xenos::GPUSwap(x, xenos::Endian::k8in32); };
  const auto real = [&](u32 x) { return std::bit_cast<f32>(troca(x)); };
  const u32 d1 = v.real ? 2 : 1, d2 = d1 + 1;
  const bool tem2 = v.o[0] == kD2 || v.o[1] == kD2 || v.conta == 2;
  const bool u0 = p.imagens > 0 && v.o[0] != kUv, uv_pronto = p.imagens > 0 && v.o[0] == kUv;
  const u32 lu0 = v.o[0] == kU1 ? 2 : 0;
  const bool u1 = p.imagens > 1;
  const u8 tc = p.cor != 9 ? v.o[p.cor] : u8(kNada), tb = p.borda != 9 ? v.o[p.borda] : u8(kNada),
           tf = p.meio != 9 ? v.o[p.meio] : u8(kNada);
  const u32 fixo = usa[0] << 16 | usa[1] << 24;
  const u32 sem_meio = p.imagens ? 255u : 0u;
  const f32 c255[3] = {c(1020), c(1021), c(1022)};
  u32 peca = UINT32_MAX;
  for (u32 vez = 0; vez < j.vezes; ++vez) {
  if (v.conta == 3 && !prepara(vez * j.salto)) {
    j.pontos.resize(antes);
    return 0;
  }
  const bool salta = !j.usados.empty();
  if (!v.real && (!v.conta || v.conta == 3)) {
    JuntaCru r;
    std::memcpy(r.x, k.x, sizeof k.x);
    std::memcpy(r.y, k.y, sizeof k.y);
    std::memcpy(r.uv, k.uv, sizeof k.uv);
    if (lu0) std::memcpy(r.uv, k.uv + 2, sizeof(f32) * 6);
    r.passo = v.passo, r.d2 = tem2 ? 2 : 1, r.fixo = fixo;
    r.cor_ou = tc == kNada ? 0xFFFFFFFFu : 0, r.borda_ou = tb == kNada ? 255 : 0;
    r.meio_ou = tf == kNada ? sem_meio : 256;
    r.cor2 = tc == kD2, r.borda2 = tb == kD2, r.meio2 = tf == kD2;
    std::memcpy(&r.mul, mul, 8);
    std::memcpy(&r.som, som, 8);
    const auto faz = p.imagens == 0 ? JuntaPontos<0> : p.imagens == 1 ? JuntaPontos<1> : JuntaPontos<2>;
    faz(&s->x, j.m_pontos, salta ? j.usados.data() : nullptr, j.faixa, r);
    s += j.faixa;
    continue;
  }
  for (u32 i = 0; i < j.faixa; ++i, ++s) {
    const u32* m = j.m_pontos + (salta ? u32(j.usados[i]) : i) * v.passo;
    f32 x, y;
    if (v.real) {
      x = real(m[0]), y = real(m[1]);
    } else {
      const u32 q = troca(m[0]);
      x = f32(i16(q >> 16)), y = f32(i16(q));
    }
    const u32 a = troca(m[d1]), b = tem2 ? troca(m[d2]) : 0;
    if (v.conta && v.conta < 3) {
      const f32 w = f32((v.conta == 1 ? a : b) >> 24) * (1.0f / 255.0f);
      const f32 e = std::trunc(w * c255[0] + c255[2]) * c255[1];
      const u32 z = u32(std::clamp(std::floor(e + 0.5f), 0.0f, 255.0f));
      if (z != peca) {
        peca = z;
        if (!prepara(z)) {
          j.pontos.resize(antes);
          return 0;
        }
      }
    }
    s->x = x * k.x[0] + y * k.x[1] + k.x[2];
    s->y = x * k.y[0] + y * k.y[1] + k.y[2];
    s->uv[0] = s->uv[1] = s->uv[2] = s->uv[3] = 0.0f;
    if (uv_pronto) {
      s->uv[0] = real(m[v.passo - 2]), s->uv[1] = real(m[v.passo - 1]);
      if (v.passo == 6) s->uv[0] = real(m[4]), s->uv[1] = real(m[5]);
    } else if (u0) {
      s->uv[0] = x * k.uv[lu0][0] + y * k.uv[lu0][1] + k.uv[lu0][2];
      s->uv[1] = x * k.uv[lu0 + 1][0] + y * k.uv[lu0 + 1][1] + k.uv[lu0 + 1][2];
    }
    if (u1) {
      s->uv[2] = x * k.uv[2][0] + y * k.uv[2][1] + k.uv[2][2];
      s->uv[3] = x * k.uv[3][0] + y * k.uv[3][1] + k.uv[3][2];
    }
    // No console a cor vem como A R G B.
    const u32 q = tc == kD2 ? b : a;
    s->cor = tc == kNada ? 0xFFFFFFFFu : (q >> 16 & 0xFF) | (q & 0xFF00) | (q & 0xFF) << 16 | (q & 0xFF000000);
    const u32 borda = tb == kNada ? 255u : (tb == kD2 ? b : a) & 0xFF;
    const u32 meio = tf == kNada ? sem_meio : (tf == kD2 ? b : a) >> 16 & 0xFF;
    s->resto = borda | meio << 8 | fixo;
    std::memcpy(s->mul, mul, 8);
    std::memcpy(s->som, som, 8);
  }
  }
  const u16* mi = reinterpret_cast<const u16*>(j.m_indices);
  const size_t ia = j.indices.size();
  j.indices.resize(ia + n);
  u16* so = j.indices.data() + ia;
  const u32 cada = n / j.vezes;
  for (u32 vez = 0; vez < j.vezes; ++vez) {
    if (!j.usados.empty()) {
      const u32 soma = u32(antes) + vez * j.faixa;
      for (u32 i = 0; i < cada; ++i) *so++ = u16(j.lugar[xenos::GPUSwap(mi[i], j.ordem) - j.menor] + soma);
      continue;
    }
    const u32 soma = u32(antes) + vez * j.faixa - j.menor;
    u16* __restrict sai = so;
    if (j.ordem == xenos::Endian::k8in16) {
      for (u32 i = 0; i < cada; ++i) sai[i] = u16(u16(mi[i] << 8 | mi[i] >> 8) + soma);
    } else {
      for (u32 i = 0; i < cada; ++i) sai[i] = u16(xenos::GPUSwap(mi[i], j.ordem) + soma);
    }
    so += cada;
  }
  ++j.desenhos;
  ++j.conta[0];
  render_target_cache_->r36s_foto_ = {};
  render_target_cache_->r36s_zero_ = {};

  static const bool confere = std::getenv("SP_CONFERE") != nullptr;
  if (confere && ShaderInterpreter::CanInterpretShader(*vs)) {
    struct Tudo : ShaderInterpreter::ExportSink {
      f32 r[8][4] = {};
      f32 pos[4] = {};
      void Export(xenos::ucode::ExportRegister e, const f32* w, u32 mascara) override {
        f32* onde = e == xenos::ucode::ExportRegister::kVSPosition ? pos : u32(e) < 8 ? r[u32(e)] : nullptr;
        for (u32 i = 0; onde && i < 4; ++i) {
          if (mascara >> i & 1) onde[i] = w[i];
        }
      }
    } tudo;
    ShaderInterpreter in(regs, physical_memory_);
    in.SetShader(*vs);
    in.SetExportSink(&tudo);
    static u32 vistos = 0, errados = 0;
    for (u32 i : {0u, n / 2, n - 1}) {
      in.GetTempRegisters()[0] = f32(v.conta == 3 ? i : xenos::GPUSwap(mi[i], j.ordem));
      in.Execute();
      const JuntaPonto& o = j.pontos[j.indices[ia + i]];
      f32 erro = std::abs(tudo.pos[0] * j.escala[0] + j.desvio[0] - o.x) +
                 std::abs(tudo.pos[1] * j.escala[1] + j.desvio[1] - o.y);
      for (u32 q = 0; q < p.imagens * 2; ++q) erro += std::abs(tudo.r[q / 2][q % 2] - o.uv[q]);
      if (p.borda != 9) erro += std::abs(tudo.r[p.borda][2] - f32(o.resto & 0xFF) / 255.0f);
      if (p.meio != 9) erro += std::abs(tudo.r[p.meio][0] - f32(o.resto >> 8 & 0xFF) / 255.0f);
      for (u32 q = 0; q < 4; ++q) {
        if (p.cor != 9) erro += std::abs(tudo.r[p.cor][q] - f32(o.cor >> (q * 8) & 0xFF) / 255.0f);
        if (p.mul != 9) erro += JuntaMeio(tudo.r[p.mul][q]) != o.mul[q];
        if (p.som != 9) erro += JuntaMeio(tudo.r[p.som][q]) != o.som[q];
      }
      ++vistos;
      if (!(erro < 0.002f) && errados++ < 40) {
        std::printf("[r36s] CONFERE errado %g em %016llx/%016llx ponto %u: pos %g %g (certo %g %g) uv %g %g (%g %g)\n",
                    erro, static_cast<unsigned long long>(vs->GetUcodeDataHash()),
                    static_cast<unsigned long long>(ps->GetUcodeDataHash()), i, o.x, o.y,
                    tudo.pos[0] * j.escala[0] + j.desvio[0], tudo.pos[1] * j.escala[1] + j.desvio[1],
                    o.uv[0], o.uv[1], tudo.r[0][0], tudo.r[0][1]);
      }
      if (!(vistos % 300000)) std::printf("[r36s] CONFERE %u pontos, %u errados\n", vistos, errados);
    }
  }
  return 1;
}

bool VulkanCommandProcessor::R36sJuntaAbre(u32 n, const VulkanShader* vs, const VulkanShader* ps,
                                           const f32* escala, const f32* desvio, u32 prof, u32 mascara) {
  R36sJunta& j = *r36s_junta_;
  j.pontos.clear(), j.indices.clear();
  j.vagas_n = 0, j.desenhos = 0;
  for (u32 i = 0; i < 2; ++i) j.escala[i] = escala[i], j.desvio[i] = desvio[i];
  if (R36sJuntaPoe(n, vs, ps) != 1) return false;
  const xenos::RegisterFile& regs = *register_file_;
  for (u32 i = 0; i < kJuntaRegsN; ++i) j.regs[i] = regs[kJuntaRegs[i]];
  j.dobra = r36s_dobra_;
  j.passe = render_target_cache_->GetLastUpdateRenderPass();
  j.tela = render_target_cache_->GetLastUpdateFramebuffer();
  const u32 estado[] = {render_target_cache_->GetLastUpdateRenderPassKey().key, prof, mascara,
                        regs[0x2201], regs[0x2202], regs[0x2204], regs[0x2205]};
  j.chave_pipeline = XXH3_64bits(estado, sizeof estado);
  j.vistos.insert(ps->GetUcodeDataHash());
  j.aberta = true;
  return true;
}

void VulkanCommandProcessor::R36sJuntaSolta() {
  if (!r36s_junta_ || !r36s_junta_->aberta) return;
  R36sJunta& j = *r36s_junta_;
  j.aberta = false;
  const gpu::vulkan::VulkanDevice* const d = GetVulkanDevice();
  const gpu::vulkan::VulkanDevice::Functions& dfn = d->GetFunctions();
  const bool com = j.vagas_n != 0;
  VkPipeline& pintura = j.pipelines[j.chave_pipeline * 2 + com];
  if (pintura == VK_NULL_HANDLE) {
    VkPipelineShaderStageCreateInfo e[2] = {};
    for (u32 i = 0; i < 2; ++i) {
      e[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
      e[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
      e[i].module = j.modulos[i ? (com ? 1 : 2) : 0];
      e[i].pName = "main";
    }
    static constexpr VkVertexInputBindingDescription kLista = {0, sizeof(JuntaPonto), VK_VERTEX_INPUT_RATE_VERTEX};
    static constexpr VkVertexInputAttributeDescription kPartes[] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, 0},          {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 8},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, 24},        {3, 0, VK_FORMAT_R8G8B8A8_UNORM, 28},
        {4, 0, VK_FORMAT_R16G16B16A16_SFLOAT, 32},   {5, 0, VK_FORMAT_R16G16B16A16_SFLOAT, 40}};
    VkPipelineVertexInputStateCreateInfo f = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    f.vertexBindingDescriptionCount = 1;
    f.pVertexBindingDescriptions = &kLista;
    f.vertexAttributeDescriptionCount = u32(std::size(kPartes));
    f.pVertexAttributeDescriptions = kPartes;
    pintura = pipeline_cache_->R36sPipeline(e, 2, f, j.layout);
    if (pintura == VK_NULL_HANDLE) {
      std::printf("[r36s] grupos desligados: a placa recusou a pintura\n");
      j.ligada = false;
      return;
    }
  }
  const size_t tp = j.pontos.size() * sizeof(JuntaPonto), ti = j.indices.size() * 2;
  VkBuffer buffer;
  VkDeviceSize onde;
  u8* m = j.memoria->Request(frame_current_, tp + ti, 16, buffer, onde);
  if (!m) return;
  std::memcpy(m, j.pontos.data(), tp);
  std::memcpy(m + tp, j.indices.data(), ti);
  VkWriteDescriptorSet w[2];
  if (com) {
    VkDescriptorImageInfo t[8] = {}, a[8] = {};
    for (u32 i = 0; i < j.cabem; ++i) {
      const R36sJunta::Vaga& g = j.vagas[i < j.vagas_n ? i : 0];
      t[i].imageView = g.vista;
      t[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      a[i].sampler = g.amostra;
    }
    bool pronta = false;
    const u32 quantas = R36sTexturas(pronta, false, j.cabem, j.cabem, j.imagens, t, a, w);
    if (!quantas) return;
    if (!pronta) dfn.vkUpdateDescriptorSets(d->GetDevice(), quantas, w, 0, nullptr);
  }
  SubmitBarriersAndEnterRenderTargetCacheRenderPass(j.passe, j.tela);
  BindExternalGraphicsPipeline(pintura, true, true, true);
  if (com) {
    deferred_command_buffer_.CmdVkBindDescriptorSets(VK_PIPELINE_BIND_POINT_GRAPHICS, j.layout, 0, 1,
                                                     &w[0].dstSet, 0, nullptr);
  }
  current_graphics_descriptor_sets_bound_up_to_date_ = 0;
  deferred_command_buffer_.CmdVkBindVertexBuffers(0, 1, &buffer, &onde);
  deferred_command_buffer_.CmdVkBindIndexBuffer(buffer, onde + tp, VK_INDEX_TYPE_UINT16);
  deferred_command_buffer_.CmdVkDrawIndexed(u32(j.indices.size()), 1, 0, 0, 0);
  r36s_vertices_ += u32(j.indices.size());
  r36s_envio_.faixa += u32(j.pontos.size());
  ++r36s_envio_.desenhos;
  ++j.conta[1];
  REX_PERF_INC("draw_calls");
  render_target_cache_->r36s_foto_ = {};
  render_target_cache_->r36s_zero_ = {};
  if (FILE* q = R36sDetalhe()) {
    std::fprintf(q, "G %u desenhos, %u indices, %u pontos, %u imagens\n", j.desenhos,
                 u32(j.indices.size()), u32(j.pontos.size()), j.vagas_n);
  }
}
}  // namespace rex::gpu::vulkan