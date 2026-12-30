#pragma once
// SP_AMOSTRA=arquivo: anota 100 vezes por segundo de processador onde a thread de video esta, e
// quanto cada thread gastou. Serve para saber o que cortar no R36S.
namespace rex::gpu::vulkan::r36s {
void ComecaAmostra();
}