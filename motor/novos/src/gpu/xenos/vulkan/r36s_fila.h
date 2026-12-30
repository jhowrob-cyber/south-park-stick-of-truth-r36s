#pragma once
// SP_FILA: quantos envios podem esperar numa fila propria, gravados e mandados para a placa por outra
// thread, enquanto a de video ja prepara os proximos. 0 faz tudo na thread de video.
//
// Regras:
// - So a thread da fila reinicia avisos (fences), grava listas de comandos e manda envios do jogo.
// - A thread de video so olha o aviso de um envio que a fila ja mandou (Enviados), porque antes disso
//   o aviso ainda pode estar aceso do uso anterior.
// - O limite de vertices e etapas vivas e cobrado aqui, logo antes de mandar.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <pthread.h>
#include <sys/resource.h>
#endif

#include "gpu/xenos/host/r36s_janela.h"
#include "gpu/xenos/host/vulkan/r36s_porta.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/vulkan/deferred_command_buffer.h"

namespace rex::gpu::vulkan {

class R36sFila {
 public:
  struct Pedido {
    std::unique_ptr<DeferredCommandBuffer> lista;
    VkFence aviso = VK_NULL_HANDLE;
    u64 numero = 0;
    u32 vertices = 0, faixa = 0, desenhos = 0, passes = 0, peso = 0;
    std::vector<VkSemaphore> esperas;
    std::vector<VkPipelineStageFlags> etapas;
  };

  static u32 Tamanho() {
    static const u32 v = rex::gpu::r36s::LeMb("SP_FILA", 0);
    return v;
  }

  R36sFila(const VulkanCommandProcessor& dono, const gpu::vulkan::VulkanDevice* placa)
      : dono_(dono), placa_(placa) {
    {
      std::lock_guard<std::mutex> l(porta_.m);
      porta_.cabe = [this] { return CabeTela(); };
    }
    thread_ = std::thread([this] { Roda(); });
  }

  // Manda tudo o que falta antes de sair. A placa ja precisa ter terminado.
  ~R36sFila() {
    {
      std::lock_guard<std::mutex> l(m_);
      fim_ = true;
    }
    tem_.notify_all();
    thread_.join();
    const auto& dfn = placa_->GetFunctions();
    {
      std::lock_guard<std::mutex> l(porta_.m);
      porta_.cabe = nullptr;
      porta_.Espera(placa_, UINT64_MAX);
      if (porta_.aviso) dfn.vkDestroyFence(placa_->GetDevice(), porta_.aviso, nullptr);
      porta_.aviso = VK_NULL_HANDLE;
      porta_.viva = false;
    }
    for (const Viva& v : vivas_) dfn.vkDestroyCommandPool(placa_->GetDevice(), v.pool, nullptr);
    for (const Viva& v : livres_) dfn.vkDestroyCommandPool(placa_->GetDevice(), v.pool, nullptr);
  }

  // Uma lista vazia para trocar com a que a thread de video acabou de encher.
  std::unique_ptr<DeferredCommandBuffer> Lista() {
    {
      std::lock_guard<std::mutex> l(m_);
      if (!listas_.empty()) {
        auto p = std::move(listas_.back());
        listas_.pop_back();
        return p;
      }
    }
    return std::make_unique<DeferredCommandBuffer>(dono_, size_t{64} * 1024);
  }

  // Espera haver lugar e poe na fila.
  void Poe(Pedido&& p) {
    {
      std::unique_lock<std::mutex> l(m_);
      saiu_.wait(l, [this] { return fila_.size() < Tamanho() || falhou_.load(); });
      fila_.push_back(std::move(p));
    }
    tem_.notify_one();
  }

  // Volta quando o envio com este numero ja foi mandado para a placa. Falso se a placa caiu.
  bool Espera(u64 numero) {
    if (enviados_.load(std::memory_order_acquire) < numero) {
      std::unique_lock<std::mutex> l(m_);
      saiu_.wait(l, [&] { return enviados_.load(std::memory_order_acquire) >= numero; });
    }
    return !falhou_.load();
  }

  u64 Enviados() const { return enviados_.load(std::memory_order_acquire); }
  bool Falhou() const { return falhou_.load(); }
  VkResult Erro() const { return erro_; }

 private:
  struct Viva {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer lista = VK_NULL_HANDLE;
    VkFence aviso = VK_NULL_HANDLE;
    u32 passes = 0, peso = 0;
  };
  using Relogio = std::chrono::steady_clock;

  static double Ms(Relogio::time_point a, Relogio::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
  }

  void Solta() {
    livres_.push_back(vivas_.front());
    vivas_.pop_front();
  }

  // Chamada pela thread que mostra a imagem, com a porta presa: espera caber a etapa da tela.
  bool CabeTela() {
    const u32 etapas = rex::gpu::r36s::Passes();
    ++porta_.telas;
    bool esperou = false;
    while (etapas && !vivas_.empty()) {
      const VkResult r = placa_->GetFunctions().vkWaitForFences(
          placa_->GetDevice(), 1, &vivas_.front().aviso, VK_TRUE, 0);
      if (r == VK_SUCCESS) {
        Solta();
        continue;
      }
      if (r != VK_TIMEOUT) return false;
      u32 passes = 1;
      for (const Viva& v : vivas_) passes += v.passes;
      if (passes <= etapas) break;
      esperou = true;
      if (placa_->GetFunctions().vkWaitForFences(placa_->GetDevice(), 1, &vivas_.front().aviso,
                                                 VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        return false;
      }
      Solta();
    }
    porta_.esperas += esperou;
    return true;
  }

  VkResult Limita(const Pedido& p) {
    const auto& dfn = placa_->GetFunctions();
    // A thread de video so devolve um aviso depois de o ver aceso: quem o usava ja terminou.
    while (std::any_of(vivas_.begin(), vivas_.end(),
                       [&](const Viva& v) { return v.aviso == p.aviso; })) {
      Solta();
    }
    while (!vivas_.empty()) {
      const VkResult r = dfn.vkWaitForFences(placa_->GetDevice(), 1, &vivas_.front().aviso, VK_TRUE, 0);
      if (r == VK_TIMEOUT) break;
      if (r != VK_SUCCESS) return r;
      Solta();
    }
    if (const VkResult r = porta_.Espera(placa_, 0); r != VK_SUCCESS && r != VK_TIMEOUT) return r;
    const u32 juntos = rex::gpu::r36s::Juntos(), etapas = rex::gpu::r36s::Passes();
    while (!vivas_.empty() || porta_.viva) {
      u32 peso = p.peso + (porta_.viva ? rex::gpu::r36s::PesoEtapas(2) : 0);
      u32 passes = p.passes + (porta_.viva ? 1 : 0);
      for (const Viva& v : vivas_) {
        peso += v.peso;
        passes += v.passes;
      }
      const bool cheia = juntos && (peso > juntos ||
                                    (etapas && p.passes && passes > std::max(etapas, p.passes)));
      if (!cheia) {
        break;
      }
      ++esperas_;
      if (porta_.viva) {
        if (const VkResult r = porta_.Espera(placa_, UINT64_MAX); r != VK_SUCCESS) return r;
        continue;
      }
      const VkResult r =
          dfn.vkWaitForFences(placa_->GetDevice(), 1, &vivas_.front().aviso, VK_TRUE, UINT64_MAX);
      if (r != VK_SUCCESS) return r;
      Solta();
    }
    u32 peso = p.peso, passes = p.passes + (porta_.viva ? 1 : 0);
    for (const Viva& v : vivas_) {
      peso += v.peso;
      passes += v.passes;
    }
    const u32 n = static_cast<u32>(vivas_.size()) + 1;
    if (peso > maior_peso_ + 2000 || passes > mais_passes_ || n > mais_juntos_) {
      maior_peso_ = std::max(maior_peso_, peso);
      mais_passes_ = std::max(mais_passes_, passes);
      mais_juntos_ = std::max(mais_juntos_, n);
      std::printf("[r36s] fila, envio %llu: %u vertices, faixa %u, %u desenhos, %u passes; na placa "
                  "%u envios, soma %u, %u passes vivos\n",
                  static_cast<unsigned long long>(p.numero), p.vertices, p.faixa, p.desenhos,
                  p.passes, n, peso, passes);
      std::fflush(stdout);
    }
    return VK_SUCCESS;
  }

  VkResult Manda(Pedido& p) {
    const auto& dfn = placa_->GetFunctions();
    const VkDevice d = placa_->GetDevice();
    const auto t0 = Relogio::now();
    std::lock_guard<std::mutex> porta(porta_.m);
    VkResult r = Limita(p);
    if (r != VK_SUCCESS) return r;
    const auto t1 = Relogio::now();
    Viva v;
    if (!livres_.empty()) {
      v = livres_.back();
      livres_.pop_back();
      r = dfn.vkResetCommandPool(d, v.pool, 0);
    } else {
      VkCommandPoolCreateInfo ci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
      ci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
      ci.queueFamilyIndex = placa_->GetQueueFamilyGraphicsCompute();
      r = dfn.vkCreateCommandPool(d, &ci, nullptr, &v.pool);
      if (r != VK_SUCCESS) return r;
      VkCommandBufferAllocateInfo ai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
      ai.commandPool = v.pool;
      ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
      ai.commandBufferCount = 1;
      r = dfn.vkAllocateCommandBuffers(d, &ai, &v.lista);
    }
    v.aviso = p.aviso;
    v.passes = p.passes;
    v.peso = p.peso;
    // Entra ja, para a lista nunca se perder; se algo falhar, a fila para.
    vivas_.push_back(v);
    if (r != VK_SUCCESS) return r;
    VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if ((r = dfn.vkBeginCommandBuffer(v.lista, &bi)) != VK_SUCCESS) return r;
    p.lista->Execute(v.lista);
    if ((r = dfn.vkEndCommandBuffer(v.lista)) != VK_SUCCESS) return r;
    if ((r = dfn.vkResetFences(d, 1, &p.aviso)) != VK_SUCCESS) return r;
    const auto t2 = Relogio::now();
    VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = static_cast<u32>(p.esperas.size());
    si.pWaitSemaphores = p.esperas.data();
    si.pWaitDstStageMask = p.etapas.data();
    si.commandBufferCount = 1;
    si.pCommandBuffers = &v.lista;
    {
      const gpu::vulkan::VulkanDevice::Queue::Acquisition q =
          placa_->AcquireQueue(placa_->GetQueueFamilyGraphicsCompute(), 0);
      r = dfn.vkQueueSubmit(q.GetQueue(), 1, &si, p.aviso);
    }
    const auto t3 = Relogio::now();
    espera_ += Ms(t0, t1);
    grava_ += Ms(t1, t2);
    envia_ += Ms(t2, t3);
    ++feitos_;
    return r;
  }

  void Conta(double parada) {
    static const bool ligado = std::getenv("SP_TEMPOS") != nullptr;
    parada_ += parada;
    const auto agora = Relogio::now();
    const double ms = Ms(inicio_, agora);
    if (!ligado || ms < 10000) return;
    double cpu = 0;
#if defined(__linux__)
    rusage r = {};
    getrusage(RUSAGE_THREAD, &r);
    const double c = (r.ru_utime.tv_sec + r.ru_stime.tv_sec) * 1000.0 +
                     (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1000.0;
    cpu = c - cpu_;
    cpu_ = c;
#endif
    std::printf("[r36s] fila em %.0f ms: %u envios, parada %.0f, espera da placa %.0f, grava %.0f, "
                "envia %.0f, processador %.0f, %u esperas; telas %u, %u esperaram\n",
                ms, feitos_, parada_, espera_, grava_, envia_, cpu, esperas_, porta_.telas, porta_.esperas);
    std::fflush(stdout);
    inicio_ = agora;
    parada_ = espera_ = grava_ = envia_ = 0;
    feitos_ = esperas_ = 0;
  }

  void Roda() {
#if defined(__linux__)
    pthread_setname_np(pthread_self(), "SP Envio");
#endif
    for (;;) {
      Pedido p;
      const auto t0 = Relogio::now();
      {
        std::unique_lock<std::mutex> l(m_);
        tem_.wait(l, [this] { return fim_ || !fila_.empty(); });
        if (fila_.empty()) return;
        p = std::move(fila_.front());
        fila_.pop_front();
      }
      Conta(Ms(t0, Relogio::now()));
      if (!falhou_.load()) {
        const VkResult r = Manda(p);
        if (r != VK_SUCCESS) {
          erro_ = r;
          falhou_ = true;
          std::printf("[r36s] fila: envio %llu falhou = %d\n",
                      static_cast<unsigned long long>(p.numero), int(r));
          std::fflush(stdout);
        }
      }
      p.lista->Reset();
      {
        std::lock_guard<std::mutex> l(m_);
        listas_.push_back(std::move(p.lista));
        enviados_.store(p.numero, std::memory_order_release);
      }
      saiu_.notify_all();
    }
  }

  R36sPorta& porta_ = R36sPorta::Unica();
  const VulkanCommandProcessor& dono_;
  const gpu::vulkan::VulkanDevice* placa_;
  std::mutex m_;
  std::condition_variable tem_, saiu_;
  std::deque<Pedido> fila_;
  std::vector<std::unique_ptr<DeferredCommandBuffer>> listas_;
  bool fim_ = false;
  std::atomic<u64> enviados_{0};
  std::atomic<bool> falhou_{false};
  VkResult erro_ = VK_SUCCESS;  // Escrito antes de falhou_.
  // So da thread da fila.
  std::deque<Viva> vivas_;
  std::vector<Viva> livres_;
  u32 maior_peso_ = 0, mais_passes_ = 0, mais_juntos_ = 0, esperas_ = 0, feitos_ = 0;
  double parada_ = 0, espera_ = 0, grava_ = 0, envia_ = 0, cpu_ = 0;
  Relogio::time_point inicio_ = Relogio::now();
  std::thread thread_;
};

}  // namespace rex::gpu::vulkan
