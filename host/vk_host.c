/* PC test only: a headless Vulkan device for the GPU renderer (a software
 * driver such as SwiftShader or lavapipe is enough). */
#include <psprecomp/render_vk.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

int host_vk_start(int scale) {
    void *lib = dlopen("libvulkan.so.1", RTLD_NOW);
    if (!lib) return -1;
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
#define I(inst, n) PFN_##n n = (PFN_##n)gipa(inst, #n)
    I(NULL, vkCreateInstance);
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VkInstance inst;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS) return -1;
    I(inst, vkEnumeratePhysicalDevices); I(inst, vkCreateDevice); I(inst, vkGetDeviceProcAddr);
    I(inst, vkGetPhysicalDeviceFeatures); I(inst, vkGetPhysicalDeviceProperties);
    uint32_t n = 1;
    VkPhysicalDevice pd;
    if (vkEnumeratePhysicalDevices(inst, &n, &pd) < 0 || !n) return -1;
    VkPhysicalDeviceFeatures has, want = { 0 };
    vkGetPhysicalDeviceFeatures(pd, &has);
    want.dualSrcBlend = has.dualSrcBlend;
    float prio = 1;
    VkDeviceQueueCreateInfo q = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1,
                                  .pQueuePriorities = &prio };
    VkDeviceCreateInfo di = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1,
                              .pQueueCreateInfos = &q, .pEnabledFeatures = &want };
    VkDevice dev;
    if (vkCreateDevice(pd, &di, NULL, &dev) != VK_SUCCESS) return -1;
    PFN_vkGetDeviceQueue getq = (PFN_vkGetDeviceQueue)vkGetDeviceProcAddr(dev, "vkGetDeviceQueue");
    psp_vk_host h = { inst, pd, dev, VK_NULL_HANDLE, 0, gipa, (int)has.dualSrcBlend };
    getq(dev, 0, 0, &h.queue);
    VkPhysicalDeviceProperties pp;
    vkGetPhysicalDeviceProperties(pd, &pp);
    fprintf(stderr, "vulkan: %s\n", pp.deviceName);
    return psp_vk_init(&h, scale);
}
