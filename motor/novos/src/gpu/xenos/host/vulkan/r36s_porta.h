#pragma once
// Por aqui passam, um de cada vez, os envios da fila do jogo e o envio que poe a imagem na tela.
// A placa do R36S so aguenta 2 etapas vivas (SP_PASSES). A da tela saia por outra thread, sem entrar
// na conta, e a terceira etapa derrubava a placa ("Failed to map memory on GPU").
#include <functional>
#include <mutex>

#include "gpu/xenos/host/vulkan/vulkan_device.h"

namespace rex::gpu::vulkan {

struct R36sPorta {
  std::mutex m;  // Protege tudo abaixo e as listas vivas da fila.
  // Posta pela fila: espera ate caber mais uma etapa. Vazia quando a fila nao existe.
  std::function<bool()> cabe;
  VkFence aviso = VK_NULL_HANDLE;  // Acende quando a etapa da tela termina.
  bool viva = false;
  unsigned telas = 0, esperas = 0;

  static R36sPorta& Unica() {
    static R36sPorta p;
    return p;
  }
  VkResult Espera(const VulkanDevice* placa, u64 prazo) {
    if (!viva) return VK_SUCCESS;
    const VkResult r =
        placa->GetFunctions().vkWaitForFences(placa->GetDevice(), 1, &aviso, VK_TRUE, prazo);
    if (r == VK_SUCCESS) viva = false;
    return r;
  }
  // Com m preso, antes de mandar a tela.
  bool Prepara(const VulkanDevice* placa) {
    const auto& dfn = placa->GetFunctions();
    if (Espera(placa, UINT64_MAX) != VK_SUCCESS || !cabe()) return false;
    if (aviso == VK_NULL_HANDLE) {
      const VkFenceCreateInfo ci = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
      return dfn.vkCreateFence(placa->GetDevice(), &ci, nullptr, &aviso) == VK_SUCCESS;
    }
    return dfn.vkResetFences(placa->GetDevice(), 1, &aviso) == VK_SUCCESS;
  }
};

}  // namespace rex::gpu::vulkan