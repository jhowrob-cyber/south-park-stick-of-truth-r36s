// Rastreador (SP_RASTRO=pasta): confere cada comando na placa e diz qual ela recusou.
// Incluido por r36s_layer.cpp, dentro do namespace anonimo.
void GravaProntos();

namespace rastro {

// Sai na hora, sem esperar o driver, que pode estar travado.
[[noreturn]] void Sai(int codigo) {
  GravaProntos();
  std::fflush(stdout);
#if defined(_WIN32)
  TerminateProcess(GetCurrentProcess(), UINT(codigo));
#endif
  std::_Exit(codigo);
}

struct Pipe {
  uint64_t chave = 0;
  std::string texto;
  std::vector<uint64_t> mods;
};
struct Passe {
  std::string texto;
  bool divide = false;
};
struct Op {
  std::string texto;
  uint64_t chave = 0;
  std::vector<uint64_t> mods;
  uint32_t marca = 0;  // valor escrito pela placa quando este comando terminou
};
struct Cb {
  std::vector<Op> ops;
  uint32_t vaga = 0, marca = 0;
  VkPipeline pipe[2] = {};
  bool passe = false, consulta = false;
  VkRenderPassBeginInfo bi = {};
  std::vector<VkClearValue> cores;
};

std::mutex m;
std::unordered_map<VkCommandBuffer, Cb> cbs;
std::unordered_map<VkPipeline, Pipe> pipes;
std::unordered_map<VkRenderPass, Passe> passes;
std::unordered_map<VkShaderModule, uint64_t> mods;
std::unordered_map<uint64_t, std::vector<uint32_t>> codigos;
std::unordered_set<uint64_t> pular;
VkBuffer buf = VK_NULL_HANDLE;
uint32_t* mapa = nullptr;
constexpr uint32_t kVagas = 4096, kAmostra = 4096;
uint32_t amostra = 0;  // copia de textura que esta sendo olhada
uint32_t vagas = 0, envios = 0, comandos = 0, pulados = 0;

const char* Pasta() {
  static const char* p = std::getenv("SP_RASTRO");
  return p;
}
bool On() { return Pasta() && buf; }
// SP_PERFIL=1: em vez de dividir os passes, mede quanto a placa demora em cada etapa.
bool Perfil() {
  static const bool p = std::getenv("SP_PERFIL") != nullptr;
  return p;
}

uint64_t Hash(const void* p, size_t n, uint64_t h = 0xcbf29ce484222325ull) {
  const auto* b = static_cast<const uint8_t*>(p);
  for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 0x100000001b3ull;
  return h;
}

template <typename... A>
std::string Fmt(const char* f, A... a) {
  char t[400];
  std::snprintf(t, sizeof t, f, a...);
  return t;
}

void Abre() {
  if (!Pasta()) return;
  VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  bi.size = kVagas * 4 + kAmostra;
  bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  VkBuffer b;
  if (g.CreateBuffer(g.d, &bi, nullptr, &b)) return;
  VkMemoryRequirements r;
  g.GetBufferMemoryRequirements(g.d, b, &r);
  const VkMemoryPropertyFlags f =
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, r.size,
                             MemType(r.memoryTypeBits, f, f)};
  VkDeviceMemory mem;
  void* p;
  if (g.AllocateMemory(g.d, &ai, nullptr, &mem) || g.BindBufferMemory(g.d, b, mem, 0) ||
      g.MapMemory(g.d, mem, 0, VK_WHOLE_SIZE, 0, &p)) {
    Say("rastro: sem memoria");
    return;
  }
  mapa = static_cast<uint32_t*>(p);
  buf = b;
  if (FILE* l = std::fopen((std::string(Pasta()) + "/pular.txt").c_str(), "r")) {
    unsigned long long k;
    while (std::fscanf(l, "%llx", &k) == 1) pular.insert(k);
    std::fclose(l);
  }
  Say("rastro ligado, %zu comandos para pular", pular.size());
}

void Modulo(VkShaderModule mod, const VkShaderModuleCreateInfo* ci) {
  if (!On()) return;
  const uint64_t h = Hash(ci->pCode, ci->codeSize);
  std::lock_guard<std::mutex> l(m);
  mods[mod] = h;
  codigos.try_emplace(h, ci->pCode, ci->pCode + ci->codeSize / 4);
}

void RPasse(VkRenderPass rp, const VkRenderPassCreateInfo* ci) {
  if (!On()) return;
  Passe p;
  p.divide = ci->subpassCount == 1;
  for (uint32_t i = 0; i < ci->attachmentCount; ++i) {
    const auto& a = ci->pAttachments[i];
    const VkFormat f = a.format;
    const bool ds = f >= VK_FORMAT_D16_UNORM && f <= VK_FORMAT_D32_SFLOAT_S8_UINT;
    p.divide &= a.loadOp == VK_ATTACHMENT_LOAD_OP_LOAD &&
                a.storeOp == VK_ATTACHMENT_STORE_OP_STORE && a.initialLayout == a.finalLayout;
    if (ds) {
      p.divide &= a.stencilLoadOp == VK_ATTACHMENT_LOAD_OP_LOAD &&
                  a.stencilStoreOp == VK_ATTACHMENT_STORE_OP_STORE;
    }
    p.texto += Fmt("%sf%dx%d", i ? "+" : "", int(f), int(a.samples));
  }
  std::lock_guard<std::mutex> l(m);
  passes[rp] = p;
}

void PipeG(VkPipeline o, const VkGraphicsPipelineCreateInfo& c) {
  if (!On()) return;
  Pipe p;
  std::lock_guard<std::mutex> l(m);
  uint32_t estagios = 0;
  p.texto = "passe[" + passes[c.renderPass].texto + "]";
  for (uint32_t i = 0; i < c.stageCount; ++i) {
    const uint64_t h = mods[c.pStages[i].module];
    estagios |= c.pStages[i].stage;
    p.mods.push_back(h);
    p.texto += Fmt(" s%x=%016llx", unsigned(c.pStages[i].stage), (unsigned long long)h);
  }
  uint32_t mascara = 0, mistura = 0, prof = 0;
  if (c.pColorBlendState) {
    for (uint32_t i = 0; i < c.pColorBlendState->attachmentCount; ++i) {
      mascara |= c.pColorBlendState->pAttachments[i].colorWriteMask << (i * 4);
      mistura |= c.pColorBlendState->pAttachments[i].blendEnable << i;
    }
  }
  if (c.pDepthStencilState) {
    const auto& d = *c.pDepthStencilState;
    prof = d.depthTestEnable | d.depthWriteEnable << 1 | d.stencilTestEnable << 2 |
           d.depthBoundsTestEnable << 3 | d.depthCompareOp << 4;
  }
  const auto* ms = c.pMultisampleState;
  p.texto += Fmt(
      " est%x topo%d rest%d am%d mask%x as%d a2c%d cores%x mist%x prof%x clamp%d desc%d vb%u",
      estagios, int(c.pInputAssemblyState->topology),
      int(c.pInputAssemblyState->primitiveRestartEnable), ms ? int(ms->rasterizationSamples) : 0,
      ms && ms->pSampleMask ? ms->pSampleMask[0] : ~0u, ms ? int(ms->sampleShadingEnable) : 0,
      ms ? int(ms->alphaToCoverageEnable) : 0, mascara, mistura, prof,
      int(c.pRasterizationState->depthClampEnable),
      int(c.pRasterizationState->rasterizerDiscardEnable),
      c.pVertexInputState ? c.pVertexInputState->vertexBindingDescriptionCount : 0);
  p.chave = Hash(p.texto.data(), p.texto.size());
  pipes[o] = std::move(p);
}

void PipeC(VkPipeline o, const VkComputePipelineCreateInfo& c) {
  if (!On()) return;
  Pipe p;
  std::lock_guard<std::mutex> l(m);
  p.mods = {mods[c.stage.module]};
  p.texto = Fmt("calculo=%016llx", (unsigned long long)p.mods[0]);
  p.chave = Hash(p.texto.data(), p.texto.size());
  pipes[o] = std::move(p);
}

// Barreira total e a placa escreve o numero do comando que acabou.
void Marca(VkCommandBuffer cb, Cb& c) {
  if (c.ops.empty() || c.ops.back().marca) return;
  const uint32_t v = ++c.marca;
  for (size_t i = c.ops.size(); i-- && !c.ops[i].marca;) c.ops[i].marca = v;
  VkMemoryBarrier b = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_MEMORY_WRITE_BIT,
                       VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
  const VkPipelineStageFlags t = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  g.CmdPipelineBarrier(cb, t, t, 0, 1, &b, 0, nullptr, 0, nullptr);
  g.CmdFillBuffer(cb, buf, c.vaga * 4, 4, v);
  g.CmdPipelineBarrier(cb, t, t, 0, 1, &b, 0, nullptr, 0, nullptr);
}

// Devolve falso quando o comando esta na lista de pular.
bool Novo(Cb& c, int ponto, std::string texto) {
  Op o;
  if (ponto >= 0) {
    const auto p = pipes.find(c.pipe[ponto]);
    if (p != pipes.end()) {
      o.chave = p->second.chave;
      o.mods = p->second.mods;
      texto += " " + p->second.texto;
    }
  } else {
    o.chave = Hash(texto.data(), texto.size());
  }
  if (pular.count(o.chave)) {
    ++pulados;
    return false;
  }
  o.texto = std::move(texto);
  c.ops.push_back(std::move(o));
  ++comandos;
  return true;
}

VKAPI_ATTR VkResult VKAPI_CALL Begin(VkCommandBuffer cb, const VkCommandBufferBeginInfo* i) {
  {
    std::lock_guard<std::mutex> l(m);
    Cb& c = cbs[cb];
    const uint32_t vaga = c.vaga ? c.vaga : ++vagas % kVagas;
    c = {};
    c.vaga = vaga;
  }
  return g.BeginCommandBuffer(cb, i);
}
VKAPI_ATTR void VKAPI_CALL BindPipe(VkCommandBuffer cb, VkPipelineBindPoint p, VkPipeline o) {
  if (p <= VK_PIPELINE_BIND_POINT_COMPUTE) {
    std::lock_guard<std::mutex> l(m);
    cbs[cb].pipe[p] = o;
  }
  g.CmdBindPipeline(cb, p, o);
}
VKAPI_ATTR void VKAPI_CALL BeginRP(VkCommandBuffer cb, const VkRenderPassBeginInfo* i,
                                   VkSubpassContents s) {
  {
    std::lock_guard<std::mutex> l(m);
    Cb& c = cbs[cb];
    Marca(cb, c);
    c.bi = *i;
    c.bi.pNext = nullptr;
    c.cores.assign(i->pClearValues, i->pClearValues + i->clearValueCount);
    c.passe = true;
    Novo(c, -1, Fmt("abre passe[%s] %ux%u", passes[i->renderPass].texto.c_str(),
                    i->renderArea.extent.width, i->renderArea.extent.height));
  }
  g.CmdBeginRenderPass(cb, i, s);
}
VKAPI_ATTR void VKAPI_CALL EndRP(VkCommandBuffer cb) {
  g.CmdEndRenderPass(cb);
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  c.passe = false;
  Marca(cb, c);
}
// Fecha e reabre o passe, para cada desenho ser conferido sozinho.
void Divide(VkCommandBuffer cb, Cb& c) {
  if (Perfil() || !c.passe || c.consulta || !passes[c.bi.renderPass].divide) return;
  g.CmdEndRenderPass(cb);
  Marca(cb, c);
  c.bi.pClearValues = c.cores.data();
  g.CmdBeginRenderPass(cb, &c.bi, VK_SUBPASS_CONTENTS_INLINE);
}
VKAPI_ATTR void VKAPI_CALL Draw(VkCommandBuffer cb, uint32_t a, uint32_t b, uint32_t c0,
                                uint32_t d) {
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (!Novo(c, 0, Fmt("desenho %u vertices", a))) return;
  g.CmdDraw(cb, a, b, c0, d);
  Divide(cb, c);
}
VKAPI_ATTR void VKAPI_CALL DrawI(VkCommandBuffer cb, uint32_t a, uint32_t b, uint32_t c0, int32_t d,
                                 uint32_t e) {
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (!Novo(c, 0, Fmt("desenho %u indices", a))) return;
  g.CmdDrawIndexed(cb, a, b, c0, d, e);
  Divide(cb, c);
}
VKAPI_ATTR void VKAPI_CALL Disp(VkCommandBuffer cb, uint32_t x, uint32_t y, uint32_t z) {
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (!Novo(c, 1, Fmt("calculo %ux%ux%u", x, y, z))) return;
  g.CmdDispatch(cb, x, y, z);
  Marca(cb, c);
}
VKAPI_ATTR void VKAPI_CALL CopyBI(VkCommandBuffer cb, VkBuffer b, VkImage i, VkImageLayout y,
                                  uint32_t n, const VkBufferImageCopy* r) {
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (!Novo(c, -1, Fmt("copia para imagem %ux%ux%u linha%u offset%llx mip%u asp%x (%u)",
                       r->imageExtent.width, r->imageExtent.height, r->imageExtent.depth,
                       r->bufferRowLength, (unsigned long long)r->bufferOffset,
                       r->imageSubresource.mipLevel, unsigned(r->imageSubresource.aspectMask), n))) {
    return;
  }
  g.CmdCopyBufferToImage(cb, b, i, y, n, r);
  static uint32_t vez = 0;
  if (Perfil() && r->imageExtent.width == r->bufferRowLength && r->imageExtent.height > 300 &&
      vez++ % 25 == 0 && !amostra) {
    amostra = r->imageExtent.width;
    VkBufferCopy k = {r->bufferOffset + VkDeviceSize(r->bufferRowLength) * 180, kVagas * 4,
                      std::min<uint32_t>(kAmostra, r->bufferRowLength)};
    g.CmdCopyBuffer(cb, b, buf, 1, &k);
  }
  Marca(cb, c);
}
VKAPI_ATTR void VKAPI_CALL CopyII(VkCommandBuffer cb, VkImage a, VkImageLayout ya, VkImage b,
                                  VkImageLayout yb, uint32_t n, const VkImageCopy* r) {
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (!Novo(c, -1, Fmt("guarda imagem %ux%u asp%x", r->extent.width, r->extent.height,
                       unsigned(r->srcSubresource.aspectMask)))) {
    return;
  }
  g.CmdCopyImage(cb, a, ya, b, yb, n, r);
  Marca(cb, c);
}
VKAPI_ATTR void VKAPI_CALL ClearImg(VkCommandBuffer cb, VkImage i, VkImageLayout y,
                                    const VkClearColorValue* v, uint32_t n,
                                    const VkImageSubresourceRange* r) {
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (!Novo(c, -1, Fmt("limpa imagem camadas%u", r->layerCount))) return;
  g.CmdClearColorImage(cb, i, y, v, n, r);
  Marca(cb, c);
}
VKAPI_ATTR void VKAPI_CALL BeginQ(VkCommandBuffer cb, VkQueryPool p, uint32_t q,
                                  VkQueryControlFlags f) {
  {
    std::lock_guard<std::mutex> l(m);
    cbs[cb].consulta = true;
  }
  g.CmdBeginQuery(cb, p, q, f);
}
VKAPI_ATTR void VKAPI_CALL EndQ(VkCommandBuffer cb, VkQueryPool p, uint32_t q) {
  {
    std::lock_guard<std::mutex> l(m);
    cbs[cb].consulta = false;
  }
  g.CmdEndQuery(cb, p, q);
}
VKAPI_ATTR VkResult VKAPI_CALL Image(VkDevice d, const VkImageCreateInfo* ci,
                                     const VkAllocationCallbacks* al, VkImage* o) {
  VkImageFormatProperties p = {};
  const VkResult q = Inst<PFN_vkGetPhysicalDeviceImageFormatProperties>(
      "vkGetPhysicalDeviceImageFormatProperties")(g_phys, ci->format, ci->imageType, ci->tiling,
                                                  ci->usage, ci->flags, &p);
  VkFormatProperties fp = {};
  Formats(g_phys, ci->format, &fp);
  const auto t = fp.optimalTilingFeatures;
  std::string ruim;
  if (q) ruim += Fmt(" consulta=%d", int(q));
  if (!q && !(p.sampleCounts & ci->samples)) ruim += Fmt(" amostras(%x)", p.sampleCounts);
  if (!q && (ci->mipLevels > p.maxMipLevels || ci->arrayLayers > p.maxArrayLayers)) ruim += " tam";
  if ((ci->usage & VK_IMAGE_USAGE_SAMPLED_BIT) && !(t & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))
    ruim += " amostragem";
  if ((ci->usage & VK_IMAGE_USAGE_STORAGE_BIT) && !(t & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT))
    ruim += " storage";
  if ((ci->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) &&
      !(t & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT))
    ruim += " cor";
  if ((ci->usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) &&
      !(t & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
    ruim += " profundidade";
  static std::atomic<uint32_t> n{0};
  if (!ruim.empty() || n++ < 40) {
    Say("imagem f%d t%d %ux%ux%u mip%u cam%u am%d uso%x fl%x%s%s", int(ci->format),
        int(ci->imageType), ci->extent.width, ci->extent.height, ci->extent.depth, ci->mipLevels,
        ci->arrayLayers, int(ci->samples), ci->usage, ci->flags, ruim.empty() ? "" : " RUIM:",
        ruim.c_str());
  }
  return g.CreateImage(d, ci, al, o);
}

void Culpado(const Op& o) {
  Say("CULPADO %016llx: %s", (unsigned long long)o.chave, o.texto.c_str());
  const std::string d = Pasta();
  if (FILE* f = std::fopen((d + "/pular.txt").c_str(), "a")) {
    std::fprintf(f, "%016llx\n", (unsigned long long)o.chave);
    std::fclose(f);
  }
  for (uint64_t h : o.mods) {
    const auto& v = codigos[h];
    if (FILE* f = std::fopen(Fmt("%s/%016llx.spv", Pasta(), (unsigned long long)h).c_str(), "wb")) {
      std::fwrite(v.data(), 4, v.size(), f);
      std::fclose(f);
    }
  }
}

// Etapa que nao passa pelos outros ganchos (copia de memoria).
void Outro(VkCommandBuffer cb, std::string texto) {
  if (!On() || !Perfil()) return;
  std::lock_guard<std::mutex> l(m);
  Cb& c = cbs[cb];
  if (Novo(c, -1, std::move(texto))) Marca(cb, c);
}

struct Gasto {
  uint32_t n = 0;
  uint64_t us = 0;
};
std::unordered_map<std::string, Gasto> gastos;
uint64_t g_us = 0;

// Olha a marca que a placa escreve e soma o tempo de cada etapa.
void Mede(const Cb& c, std::chrono::steady_clock::time_point& t) {
  const volatile uint32_t* p = &mapa[c.vaga];
  const auto fim = std::chrono::steady_clock::now() + std::chrono::seconds(3);
  size_t k = 0;
  uint32_t visto = 0;
  while (visto < c.marca) {
    const uint32_t v = *p;
    const auto a = std::chrono::steady_clock::now();
    if (v == visto) {
      if (a > fim) return;
      std::this_thread::sleep_for(std::chrono::microseconds(50));
      continue;
    }
    const uint64_t us = std::chrono::duration_cast<std::chrono::microseconds>(a - t).count();
    t = a;
    g_us += us;
    const uint32_t etapas = v - visto;
    while (visto < v) {
      ++visto;
      std::string nome;
      uint32_t desenhos = 0;
      for (; k < c.ops.size() && c.ops[k].marca == visto; ++k) {
        if (nome.empty()) nome = c.ops[k].texto;
        if (!c.ops[k].mods.empty() && ++desenhos == 1 && nome != c.ops[k].texto) {
          nome += " | " + c.ops[k].texto;
        }
      }
      Gasto& x = gastos[Fmt("%u desenhos | ", desenhos) + nome];
      ++x.n;
      x.us += us / etapas;
    }
  }
}
void Mostra() {
  std::vector<std::pair<std::string, Gasto>> v(gastos.begin(), gastos.end());
  std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.us > b.second.us; });
  Say("perfil: %u envios, %llu ms na placa", envios, (unsigned long long)(g_us / 1000));
  for (size_t i = 0; i < v.size() && i < 40; ++i) {
    Say("  %6llu ms %5ux %s", (unsigned long long)(v[i].second.us / 1000), v[i].second.n,
        v[i].first.c_str());
  }
  gastos.clear();
  g_us = 0;
}

// Chamado com a fila presa. Envia, espera e confere.
VkResult Envia(VkQueue q, uint32_t n, const VkSubmitInfo* s, VkFence f) {
  std::lock_guard<std::mutex> l(m);
  for (uint32_t i = 0; i < n; ++i) {
    for (uint32_t j = 0; j < s[i].commandBufferCount; ++j) {
      mapa[cbs[s[i].pCommandBuffers[j]].vaga] = 0;
    }
  }
  auto antes = std::chrono::steady_clock::now();
  const VkResult r = g.QueueSubmit(q, n, s, f);
  if (!r && Perfil()) {
    for (uint32_t i = 0; i < n; ++i) {
      for (uint32_t j = 0; j < s[i].commandBufferCount; ++j) {
        Mede(cbs[s[i].pCommandBuffers[j]], antes);
      }
    }
    if ((envios + 1) % 100 == 0) Mostra();
  }
  const VkResult w = r ? r : g.QueueWaitIdle(q);
  ++envios;
  static const int falso =
      std::getenv("SP_RASTRO_FALHA") ? std::atoi(std::getenv("SP_RASTRO_FALHA")) : 0;
  bool ruim = w != VK_SUCCESS;
  for (uint32_t i = 0; i < n; ++i) {
    for (uint32_t j = 0; j < s[i].commandBufferCount; ++j) {
      const Cb& c = cbs[s[i].pCommandBuffers[j]];
      uint32_t v = mapa[c.vaga];
      if (falso && envios >= uint32_t(falso) && c.marca > 6) v = c.marca / 2;
      if (v >= c.marca) continue;
      Say("RECUSADO no envio %u: parou em %u de %u (r=%d w=%d)", envios, v, c.marca, int(r),
          int(w));
      size_t k = 0;
      while (k < c.ops.size() && c.ops[k].marca <= v) ++k;
      for (size_t x = k > 6 ? k - 6 : 0; x < c.ops.size() && x < k + 6; ++x) {
        Say("%s %u: %s", x == k ? " >>" : "   ", c.ops[x].marca, c.ops[x].texto.c_str());
      }
      // O proprio abre passe nao tem o que pular: vale o primeiro desenho junto dele.
      const uint32_t alvo = k < c.ops.size() ? c.ops[k].marca : 0;
      while (k + 1 < c.ops.size() && c.ops[k].mods.empty() && c.ops[k + 1].marca == alvo) ++k;
      if (k < c.ops.size()) Culpado(c.ops[k]);
      Sai(77);
    }
  }
  if (ruim) {
    Say("RECUSADO no envio %u sem marca faltando (r=%d w=%d)", envios, int(r), int(w));
    for (uint32_t i = 0; i < n; ++i) {
      for (uint32_t j = 0; j < s[i].commandBufferCount; ++j) {
        const Cb& c = cbs[s[i].pCommandBuffers[j]];
        uint32_t linhas = 0;
        for (size_t x = 0; x < c.ops.size() && linhas < 40; ++x) {
          size_t y = x;
          while (y + 1 < c.ops.size() && c.ops[y + 1].texto == c.ops[x].texto) ++y;
          Say("    %zux %s", y - x + 1, c.ops[x].texto.c_str());
          ++linhas;
          x = y;
        }
      }
    }
    // O Mali segue adiante depois do erro: pula o primeiro desenho do envio e tenta de novo.
    for (uint32_t i = 0; i < n; ++i) {
      for (uint32_t j = 0; j < s[i].commandBufferCount; ++j) {
        for (const Op& o : cbs[s[i].pCommandBuffers[j]].ops) {
          if (o.mods.empty()) continue;
          Culpado(o);
          Sai(77);
        }
      }
    }
    Sai(78);
  }
  if (amostra) {
    const auto* a = reinterpret_cast<const uint8_t*>(mapa + kVagas);
    const uint32_t n2 = std::min(kAmostra, amostra);
    uint32_t menor = 255, maior = 0, soma = 0;
    for (uint32_t i = 0; i < n2; ++i) {
      menor = std::min<uint32_t>(menor, a[i]);
      maior = std::max<uint32_t>(maior, a[i]);
      soma += a[i];
    }
    Say("video placa: largura %u, menor %u maior %u media %u", amostra, menor, maior, soma / n2);
    amostra = 0;
  }
  if (envios % 200 == 0) {
    Say("rastro: %u envios, %u comandos aceitos, %u pulados", envios, comandos, pulados);
  }
  return r;
}

}  // namespace rastro
