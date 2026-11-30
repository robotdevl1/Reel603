// Our Vulkan renderer: draws the Real3D scene (scene.h) between the tile
// generator's layers into an offscreen picture of any size, widescreen
// included; reads it back (headless) or shows it on an SDL3 window's
// swapchain. TECHNICAL.md 8.
#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>
#include <string>
#include <vector>
#include <functional>

namespace m3 {
struct Scene;
struct Real3D;

struct RenderSettings {
    int width = 992, height = 768;   // output picture
    bool widescreen = false;          // full-screen viewports fill the output's width
};

class VkRenderer {
public:
    // instance_exts: extra instance extensions (from SDL for a window)
    bool init(const std::vector<const char*>& instance_exts, std::string& err);
    // a window: the surface is made by the caller (SDL) from the instance
    bool attach_surface(VkSurfaceKHR surface, int width, int height, std::string& err);
    void resize_swapchain(int width, int height);
    void shutdown();
    VkInstance instance() const { return inst; }

    void set_output(const RenderSettings& s);
    const RenderSettings& output() const { return settings; }

    // the 2D layers below and above the 3D: RGBA8 (0xAABBGGRR), layer_w x 384;
    // layer_w > 496 for widescreen (centred, the extra on both sides)
    void set_layers(const uint32_t* below, const uint32_t* above, int layer_w);
    // draw one frame; textures are updated from r's dirty cells
    void draw(const Scene& scene, Real3D& r);
    // after draw(): copy the picture to rgba (width*height)
    void read_back(std::vector<uint32_t>& rgba);
    // after draw(): show it on the window (letterboxed to the swapchain)
    void present();
    std::string device_name;

private:
    struct Image { VkImage img = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; };
    struct Buffer { VkBuffer buf = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; void* map = nullptr; VkDeviceSize size = 0; };

    bool create_device(std::string& err);
    bool create_pipelines(std::string& err);
    void create_targets();
    void destroy_targets();
    uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags props);
    Image make_image(uint32_t w, uint32_t h, uint32_t layers, VkFormat fmt, VkImageUsageFlags usage, VkImageAspectFlags aspect);
    void free_image(Image& i);
    Buffer make_buffer(VkDeviceSize size, VkBufferUsageFlags usage);
    void free_buffer(Buffer& b);
    void ensure_buffer(Buffer& b, VkDeviceSize size, VkBufferUsageFlags usage);
    void barrier(VkCommandBuffer cb, VkImage img, VkImageLayout from, VkImageLayout to, VkImageAspectFlags aspect,
                 VkPipelineStageFlags src, VkAccessFlags srca, VkPipelineStageFlags dst, VkAccessFlags dsta, uint32_t layers = 1);
    void create_swapchain(int w, int h);
    void destroy_swapchain();

    VkInstance inst = VK_NULL_HANDLE;
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t qfamily = 0;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    bool frame_pending = false;

    RenderSettings settings;
    Image color, depth;
    Image sheets;                  // 2 layers 2048x1024 R16_UINT
    Image layer_img[2];            // below/above RGBA8
    int layer_w = 0, layer_alloc_w = 0;
    VkSampler sampler_nearest = VK_NULL_HANDLE;
    Buffer staging, vertices, readback;
    bool sheets_ready = false;
    std::vector<uint32_t> pending_below, pending_above;
    bool layers_dirty = false;

    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkDescriptorPool dpool = VK_NULL_HANDLE;
    VkDescriptorSet dset = VK_NULL_HANDLE;
    VkPipelineLayout model_layout = VK_NULL_HANDLE, layer_layout = VK_NULL_HANDLE;
    VkPipeline pipe_opaque = VK_NULL_HANDLE, pipe_alpha = VK_NULL_HANDLE, pipe_layer = VK_NULL_HANDLE;
    static constexpr VkFormat COLOR_FMT = VK_FORMAT_R8G8B8A8_UNORM;
    static constexpr VkFormat DEPTH_FMT = VK_FORMAT_D32_SFLOAT;

    // window
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> sc_images;
    VkFormat sc_format = VK_FORMAT_UNDEFINED;
    VkExtent2D sc_extent{};
    VkSemaphore sem_acquire = VK_NULL_HANDLE, sem_done = VK_NULL_HANDLE;
    bool swapchain_bad = false;
    int want_w = 0, want_h = 0;
};

} // namespace m3
