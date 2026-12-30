#pragma once
#include "gpu/xenos/host/vulkan/api.h"
namespace rex::gpu::vulkan::r36s {
PFN_vkGetInstanceProcAddr Wrap(PFN_vkGetInstanceProcAddr real);
}
