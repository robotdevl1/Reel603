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

// the front end's 2D (src/ui/): pixel positions, y down
struct UiVertex {
    float x, y, u, v;       // mode 0: atlas UV; mode 1: position from the shape's centre; mode 2: 0..1 on screen
    uint32_t color;         // RGBA8 (R in the low byte), interpolated
    float hw, hh, radius, feather; // mode 1: half size, corner radius, edge softness (px)
    float border;           // mode 1: > 0 draws an outline this thick
    uint32_t mode;          // 0 texture, 1 rounded rectangle, 2 the background
};
struct UiFrame {
    std::vector<UiVertex> verts; // triangles
    float time = 0;
    float background = 0;        // > 0: the animated background under everything, this opaque
};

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
    // draw one frame; textures are updated from r's dirty cells.
    // scene/r null: no game picture (the menu); ui: drawn over everything
    void draw(const Scene* scene, Real3D* r, const UiFrame* ui);
    void draw(const Scene& scene, Real3D& r) { draw(&scene, &r, nullptr); }
    // the UI's texture: RGBA8 up to ATLAS_W x ATLAS_H, uploaded with the next draw
    static constexpr int ATLAS_W = 2048, ATLAS_H = 4096;
    void set_ui_atlas(const uint32_t* rgba, int w, int h);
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
    VkSampler sampler_nearest = VK_NULL_HANDLE, sampler_linear = VK_NULL_HANDLE;
    Image ui_atlas;
    std::vector<uint32_t> pending_atlas;
    int atlas_w = 0, atlas_h = 0;
    bool atlas_dirty = false, atlas_ready = false;
    Buffer ui_vertices;
    VkDescriptorSetLayout ui_dsl = VK_NULL_HANDLE;
    VkDescriptorPool ui_dpool = VK_NULL_HANDLE;
    VkDescriptorSet ui_dset = VK_NULL_HANDLE;
    VkPipelineLayout ui_layout = VK_NULL_HANDLE;
    VkPipeline pipe_ui = VK_NULL_HANDLE, pipe_ui_bg = VK_NULL_HANDLE;
    Image bg_img;                     // the background, drawn at a lower resolution
    int bg_w = 0, bg_h = 0;
    VkDescriptorSet bg_dset = VK_NULL_HANDLE;
    bool create_ui_pipeline(std::string& err);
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
