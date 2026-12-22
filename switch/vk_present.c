/* Framebuffer PSP (480x272, di VRAM tamu) -> buffer staging -> gambar RGBA8 -> blit ke swapchain. */
#include "vk_present.h"

#include <mesabo2/mesabo2.h>
#include <psprecomp/mem.h>
#include <stdio.h>
#include <string.h>

#define W 480
#define H 272

uint32_t psp_display_framebuffer(void);
uint32_t psp_display_stride(void);
int      psp_display_format(void);

#define DEVICE_FUNCS(X) \
    X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkMapMemory) \
    X(vkCreateImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkAllocateMemory) \
    X(vkCmdPipelineBarrier) X(vkCmdCopyBufferToImage) X(vkCmdBlitImage) X(vkDeviceWaitIdle) \
    X(vkDestroyBuffer) X(vkDestroyImage) X(vkFreeMemory)
#define DECLARE(n) static PFN_##n p_##n;
DEVICE_FUNCS(DECLARE)

static MesaBo2Context ctx;
static VkPhysicalDeviceMemoryProperties memory_props;
static struct {
    VkBuffer buffer; VkDeviceMemory buffer_memory; uint8_t *mapped;
    VkImage image;   VkDeviceMemory image_memory;
} slot[MESABO2_FRAMES_IN_FLIGHT];

static int allocate(const VkMemoryRequirements *r, VkMemoryPropertyFlags want, VkDeviceMemory *out) {
    for (uint32_t i = 0; i < memory_props.memoryTypeCount; i++) {
        if (!(r->memoryTypeBits & (1u << i))) continue;
        if ((memory_props.memoryTypes[i].propertyFlags & want) != want) continue;
        VkMemoryAllocateInfo a = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .allocationSize = r->size, .memoryTypeIndex = i };
        return p_vkAllocateMemory(ctx.device, &a, NULL, out) == VK_SUCCESS ? 0 : -1;
    }
    return -1;
}

int vkp_init(void) {
    mesabo2_prepare();
    MesaBo2Config cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.app_name = "Danball Senki W";
    cfg.vsync = 1;
    cfg.fps_counter = 1;
    int rc = mesabo2_init(&cfg, &ctx);
    if (rc) { fprintf(stderr, "vulkan: mesabo2_init gagal (%d)\n", rc); return -1; }

#define LOAD(n) p_##n = (PFN_##n)ctx.gdpa(ctx.device, #n); if (!p_##n) return -1;
    DEVICE_FUNCS(LOAD)
    PFN_vkGetPhysicalDeviceMemoryProperties props =
        (PFN_vkGetPhysicalDeviceMemoryProperties)ctx.gipa(ctx.instance, "vkGetPhysicalDeviceMemoryProperties");
    if (!props) return -1;
    props(ctx.physical_device, &memory_props);

    for (int i = 0; i < MESABO2_FRAMES_IN_FLIGHT; i++) {
        VkBufferCreateInfo bi = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = W * H * 4,
                                  .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT };
        VkMemoryRequirements r;
        if (p_vkCreateBuffer(ctx.device, &bi, NULL, &slot[i].buffer) != VK_SUCCESS) return -1;
        p_vkGetBufferMemoryRequirements(ctx.device, slot[i].buffer, &r);
        if (allocate(&r, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     &slot[i].buffer_memory)) return -1;
        if (p_vkBindBufferMemory(ctx.device, slot[i].buffer, slot[i].buffer_memory, 0) != VK_SUCCESS ||
            p_vkMapMemory(ctx.device, slot[i].buffer_memory, 0, VK_WHOLE_SIZE, 0,
                          (void **)&slot[i].mapped) != VK_SUCCESS) return -1;

        VkImageCreateInfo ii = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
                                 .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = { W, H, 1 }, .mipLevels = 1,
                                 .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                                 .tiling = VK_IMAGE_TILING_OPTIMAL,
                                 .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT };
        if (p_vkCreateImage(ctx.device, &ii, NULL, &slot[i].image) != VK_SUCCESS) return -1;
        p_vkGetImageMemoryRequirements(ctx.device, slot[i].image, &r);
        if (allocate(&r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &slot[i].image_memory)) return -1;
        if (p_vkBindImageMemory(ctx.device, slot[i].image, slot[i].image_memory, 0) != VK_SUCCESS) return -1;
    }
    fprintf(stderr, "vulkan: %s, %ux%u\n", ctx.gpu_name, ctx.extent.width, ctx.extent.height);
    return 0;
}

/* Salin front buffer PSP ke RGBA8. Alpha dipaksa penuh. */
static int read_framebuffer(uint8_t *out) {
    const uint32_t base = psp_display_framebuffer(), stride = psp_display_stride();
    const int fmt = psp_display_format(), bpp = fmt == 3 ? 4 : 2;
    if (!base || !stride) return 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++, out += 4) {
            const uint32_t at = base + (y * stride + x) * bpp;
            const uint32_t p = bpp == 4 ? psp_read32(at) : psp_read16(at);
            uint32_t r, g, b;
            if (fmt == 3) { r = p & 255; g = (p >> 8) & 255; b = (p >> 16) & 255; }
            else if (fmt == 0) { r = (p & 31) << 3; g = ((p >> 5) & 63) << 2; b = ((p >> 11) & 31) << 3; }
            else if (fmt == 1) { r = (p & 31) << 3; g = ((p >> 5) & 31) << 3; b = ((p >> 10) & 31) << 3; }
            else { r = (p & 15) * 17; g = ((p >> 4) & 15) * 17; b = ((p >> 8) & 15) * 17; }
            out[0] = (uint8_t)r; out[1] = (uint8_t)g; out[2] = (uint8_t)b; out[3] = 255;
        }
    }
    return 1;
}

static void image_layout(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to,
                         VkAccessFlags src, VkAccessFlags dst) {
    VkImageMemoryBarrier b = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = src,
                               .dstAccessMask = dst, .oldLayout = from, .newLayout = to,
                               .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                               .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
                               .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
    p_vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                           0, 0, NULL, 0, NULL, 1, &b);
}

void vkp_present(int stopped) {
    MesaBo2Frame f;
    if (mesabo2_begin_frame(&ctx, &f) != 0) return;
    mesabo2_transition(&ctx, &f, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const int s = (int)f.frame_slot;
    if (stopped || !read_framebuffer(slot[s].mapped)) {
        mesabo2_clear(&ctx, &f, stopped ? 0.35f : 0.0f, 0.0f, stopped ? 0.0f : 0.25f, 1.0f);
    } else {
        image_layout(f.cmd, slot[s].image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     0, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy c = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
                                .imageExtent = { W, H, 1 } };
        p_vkCmdCopyBufferToImage(f.cmd, slot[s].buffer, slot[s].image,
                                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
        image_layout(f.cmd, slot[s].image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                     VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        VkImageBlit blit = {
            .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .srcOffsets = { { 0, 0, 0 }, { W, H, 1 } },
            .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
            .dstOffsets = { { 0, 0, 0 }, { (int32_t)ctx.extent.width, (int32_t)ctx.extent.height, 1 } } };
        p_vkCmdBlitImage(f.cmd, slot[s].image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, f.image,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
    }
    mesabo2_end_frame(&ctx, &f);
}

void vkp_shutdown(void) {
    if (!ctx.device) return;
    if (p_vkDeviceWaitIdle) p_vkDeviceWaitIdle(ctx.device);
    for (int i = 0; i < MESABO2_FRAMES_IN_FLIGHT; i++) {
        if (slot[i].buffer) p_vkDestroyBuffer(ctx.device, slot[i].buffer, NULL);
        if (slot[i].buffer_memory) p_vkFreeMemory(ctx.device, slot[i].buffer_memory, NULL);
        if (slot[i].image) p_vkDestroyImage(ctx.device, slot[i].image, NULL);
        if (slot[i].image_memory) p_vkFreeMemory(ctx.device, slot[i].image_memory, NULL);
    }
    mesabo2_shutdown(&ctx);
}
