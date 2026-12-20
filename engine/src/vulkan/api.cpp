#include "vulkan/api.hpp"

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#include <dlfcn.h>
#include <string>
#endif

#include "base/error.hpp"

namespace iso::vk {

void loadGlobal() {
  if (vkGetInstanceProcAddr) return;
#ifdef _WIN32
  const HMODULE driver = LoadLibraryA("vulkan-1.dll");
  if (!driver) fail(ISO_ERROR_DEVICE, "This computer has no Vulkan driver (vulkan-1.dll is missing)");
  vkGetInstanceProcAddr =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<void*>(GetProcAddress(driver, "vkGetInstanceProcAddr")));
#else
  void* driver = nullptr;
#ifdef __APPLE__
  if (const char* sdk = std::getenv("VULKAN_SDK"); sdk && *sdk) {
    const std::string sdkLib = std::string(sdk) + "/lib/libvulkan.1.dylib";
    driver = dlopen(sdkLib.c_str(), RTLD_NOW | RTLD_LOCAL);
  }
  if (!driver) {
    for (const char* path : {"libvulkan.1.dylib", "libvulkan.dylib", "/opt/homebrew/lib/libvulkan.1.dylib",
                             "/usr/local/lib/libvulkan.1.dylib", "libMoltenVK.dylib",
                             "/opt/homebrew/lib/libMoltenVK.dylib"}) {
      driver = dlopen(path, RTLD_NOW | RTLD_LOCAL);
      if (driver) break;
    }
  }
  if (!driver) fail(ISO_ERROR_DEVICE, "This computer has no Vulkan driver (libvulkan.1.dylib is missing)");
#else
  for (const char* path : {"libvulkan.so.1", "libvulkan.so"}) {
    driver = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (driver) break;
  }
  if (!driver) fail(ISO_ERROR_DEVICE, "This computer has no Vulkan driver (libvulkan.so.1 is missing)");
#endif
  vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(driver, "vkGetInstanceProcAddr"));
#endif
  if (!vkGetInstanceProcAddr) fail(ISO_ERROR_DEVICE, "The Vulkan driver lacks vkGetInstanceProcAddr");
#define LOAD(name) name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(nullptr, #name));
  ISO_VK_GLOBAL(LOAD)
#undef LOAD
}

void loadInstance(VkInstance instance) {
#define LOAD(name) name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(instance, #name));
#define LOAD_NEEDED(name) LOAD(name) if (!name) fail(ISO_ERROR_DEVICE, "The Vulkan driver lacks {}", #name);
  ISO_VK_INSTANCE(LOAD_NEEDED)
  ISO_VK_INSTANCE_OPTIONAL(LOAD)
  ISO_VK_PLATFORM(LOAD)
#undef LOAD_NEEDED
#undef LOAD
}

void loadDevice(VkDevice device) {
#define LOAD(name) name = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(device, #name));
#define LOAD_NEEDED(name) LOAD(name) if (!name) fail(ISO_ERROR_DEVICE, "The Vulkan driver lacks {}", #name);
  ISO_VK_DEVICE(LOAD_NEEDED)
  ISO_VK_DEVICE_OPTIONAL(LOAD)
#undef LOAD_NEEDED
#undef LOAD
}

}  // namespace iso::vk
