// Our Vulkan renderer (see vk_renderer.h). Vulkan 1.3, dynamic rendering.
#include "vk_renderer.h"
#include "scene.h"
#include "../board/real3d.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>

namespace m3 {

namespace {
const uint32_t model_vert_spv[] = {
#include "model.vert.inc"
};
const uint32_t model_frag_spv[] = {
#include "model.frag.inc"
};
const uint32_t layer_vert_spv[] = {
#include "layer.vert.inc"
};
const uint32_t layer_frag_spv[] = {
#include "layer.frag.inc"
};
const uint32_t ui_vert_spv[] = {
#include "ui.vert.inc"
};
const uint32_t ui_frag_spv[] = {
#include "ui.frag.inc"
};
#define VKCHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { fprintf(stderr, "vulkan: %s = %d\n", #x, int(r_)); } } while (0)

struct LayerPC { float rect[4]; float uv[4]; uint32_t index; };
struct UiPC { float screen[2]; float time; float pad; };
}

bool VkRenderer::init(const std::vector<const char*>& instance_exts, std::string& err) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "SegaBassNative";
    app.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    ici.enabledExtensionCount = uint32_t(instance_exts.size());
    ici.ppEnabledExtensionNames = instance_exts.data();
    if (vkCreateInstance(&ici, nullptr, &inst) != VK_SUCCESS) { err = "Vulkan 1.3 instance could not be created"; return false; }
    if (!create_device(err)) return false;
    if (!create_pipelines(err)) return false;
    if (!create_ui_pipeline(err)) return false;
    sheets = make_image(2048, 1024, 2, VK_FORMAT_R16_UINT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    create_targets();
    return true;
}

bool VkRenderer::create_device(std::string& err) {
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, nullptr);
    std::vector<VkPhysicalDevice> devs(n);
    vkEnumeratePhysicalDevices(inst, &n, devs.data());
    int best = -1, best_score = -1;
    for (uint32_t i = 0; i < n; i++) {
        VkPhysicalDeviceProperties p;
        vkGetPhysicalDeviceProperties(devs[i], &p);
        if (p.apiVersion < VK_API_VERSION_1_3) continue;
        int score = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
        if (getenv("BASS_GPU_CPU") && p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) score = 10;
        if (score > best_score) { best = int(i); best_score = score; }
    }
    if (best < 0) { err = "no Vulkan 1.3 GPU found"; return false; }
    phys = devs[best];
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(phys, &props);
    device_name = props.deviceName;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &n, nullptr);
    std::vector<VkQueueFamilyProperties> qf(n);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &n, qf.data());
    qfamily = UINT32_MAX;
    for (uint32_t i = 0; i < n; i++) if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { qfamily = i; break; }
    if (qfamily == UINT32_MAX) { err = "no graphics queue"; return false; }
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = qfamily; qci.queueCount = 1; qci.pQueuePriorities = &prio;
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    f13.dynamicRendering = VK_TRUE;
    f13.synchronization2 = VK_TRUE;
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    f2.pNext = &f13;
    const char* dexts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.pNext = &f2;
    dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
    // the swapchain extension only when the device has it (headless lavapipe may not)
    uint32_t ne = 0;
    vkEnumerateDeviceExtensionProperties(phys, nullptr, &ne, nullptr);
    std::vector<VkExtensionProperties> exts(ne);
    vkEnumerateDeviceExtensionProperties(phys, nullptr, &ne, exts.data());
    for (auto& e : exts) if (!strcmp(e.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) { dci.enabledExtensionCount = 1; dci.ppEnabledExtensionNames = dexts; }
    if (vkCreateDevice(phys, &dci, nullptr, &dev) != VK_SUCCESS) { err = "Vulkan device could not be created"; return false; }
    vkGetDeviceQueue(dev, qfamily, 0, &queue);
    VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pci.queueFamilyIndex = qfamily;
    vkCreateCommandPool(dev, &pci, nullptr, &pool);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    vkAllocateCommandBuffers(dev, &cai, &cmd);
    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    vkCreateFence(dev, &fci, nullptr, &fence);
    VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    vkCreateSemaphore(dev, &sci, nullptr, &sem_acquire);
    vkCreateSemaphore(dev, &sci, nullptr, &sem_done);
    VkSamplerCreateInfo smp{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    smp.magFilter = smp.minFilter = VK_FILTER_NEAREST;
    smp.addressModeU = smp.addressModeV = smp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    vkCreateSampler(dev, &smp, nullptr, &sampler_nearest);
    smp.magFilter = smp.minFilter = VK_FILTER_LINEAR;
    vkCreateSampler(dev, &smp, nullptr, &sampler_linear);
    return true;
}

uint32_t VkRenderer::mem_type(uint32_t bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    return 0;
}

VkRenderer::Image VkRenderer::make_image(uint32_t w, uint32_t h, uint32_t layers, VkFormat fmt, VkImageUsageFlags usage, VkImageAspectFlags aspect) {
    Image im;
    VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ic.imageType = VK_IMAGE_TYPE_2D; ic.format = fmt; ic.extent = {w, h, 1};
    ic.mipLevels = 1; ic.arrayLayers = layers; ic.samples = VK_SAMPLE_COUNT_1_BIT;
    ic.tiling = VK_IMAGE_TILING_OPTIMAL; ic.usage = usage; ic.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VKCHECK(vkCreateImage(dev, &ic, nullptr, &im.img));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, im.img, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = mem_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKCHECK(vkAllocateMemory(dev, &ai, nullptr, &im.mem));
    vkBindImageMemory(dev, im.img, im.mem, 0);
    VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vc.image = im.img;
    vc.viewType = layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
    vc.format = fmt;
    vc.subresourceRange = {aspect, 0, 1, 0, layers};
    VKCHECK(vkCreateImageView(dev, &vc, nullptr, &im.view));
    return im;
}

void VkRenderer::free_image(Image& i) {
    if (i.view) vkDestroyImageView(dev, i.view, nullptr);
    if (i.img) vkDestroyImage(dev, i.img, nullptr);
    if (i.mem) vkFreeMemory(dev, i.mem, nullptr);
    i = Image{};
}

VkRenderer::Buffer VkRenderer::make_buffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    Buffer b;
    VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bc.size = size; bc.usage = usage;
    VKCHECK(vkCreateBuffer(dev, &bc, nullptr, &b.buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev, b.buf, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = mem_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VKCHECK(vkAllocateMemory(dev, &ai, nullptr, &b.mem));
    vkBindBufferMemory(dev, b.buf, b.mem, 0);
    vkMapMemory(dev, b.mem, 0, size, 0, &b.map);
    b.size = size;
    return b;
}

void VkRenderer::free_buffer(Buffer& b) {
    if (b.buf) { vkUnmapMemory(dev, b.mem); vkDestroyBuffer(dev, b.buf, nullptr); vkFreeMemory(dev, b.mem, nullptr); }
    b = Buffer{};
}

void VkRenderer::ensure_buffer(Buffer& b, VkDeviceSize size, VkBufferUsageFlags usage) {
    if (b.size >= size) return;
    free_buffer(b);
    b = make_buffer(std::max<VkDeviceSize>(size, b.size * 2), usage);
}

void VkRenderer::barrier(VkCommandBuffer cb, VkImage img, VkImageLayout from, VkImageLayout to, VkImageAspectFlags aspect,
                         VkPipelineStageFlags src, VkAccessFlags srca, VkPipelineStageFlags dst, VkAccessFlags dsta, uint32_t layers) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img;
    b.subresourceRange = {aspect, 0, 1, 0, layers};
    b.srcAccessMask = srca; b.dstAccessMask = dsta;
    vkCmdPipelineBarrier(cb, src, dst, 0, 0, nullptr, 0, nullptr, 1, &b);
}

namespace {
VkShaderModule shader(VkDevice dev, const uint32_t* code, size_t bytes) {
    VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    c.codeSize = bytes; c.pCode = code;
    VkShaderModule m;
    vkCreateShaderModule(dev, &c, nullptr, &m);
    return m;
}
}

bool VkRenderer::create_pipelines(std::string& err) {
    VkDescriptorSetLayoutBinding b[2]{};
    b[0].binding = 0; b[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b[0].descriptorCount = 1; b[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    b[1].binding = 1; b[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b[1].descriptorCount = 2; b[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount = 2; dl.pBindings = b;
    vkCreateDescriptorSetLayout(dev, &dl, nullptr, &dsl);
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 3};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets = 1; dp.poolSizeCount = 1; dp.pPoolSizes = &ps;
    vkCreateDescriptorPool(dev, &dp, nullptr, &dpool);
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool = dpool; da.descriptorSetCount = 1; da.pSetLayouts = &dsl;
    vkAllocateDescriptorSets(dev, &da, &dset);

    VkPushConstantRange mpc{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 48};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 1; pl.pSetLayouts = &dsl; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &mpc;
    vkCreatePipelineLayout(dev, &pl, nullptr, &model_layout);
    VkPushConstantRange lpc{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(LayerPC)};
    pl.pPushConstantRanges = &lpc;
    vkCreatePipelineLayout(dev, &pl, nullptr, &layer_layout);

    VkShaderModule mv = shader(dev, model_vert_spv, sizeof model_vert_spv), mf = shader(dev, model_frag_spv, sizeof model_frag_spv);
    VkShaderModule lv = shader(dev, layer_vert_spv, sizeof layer_vert_spv), lf = shader(dev, layer_frag_spv, sizeof layer_frag_spv);

    auto build = [&](bool model, bool blend, bool depth_write, VkPipeline& out) {
        VkPipelineShaderStageCreateInfo st[2]{};
        st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = model ? mv : lv; st[0].pName = "main";
        st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = model ? mf : lf; st[1].pName = "main";
        VkVertexInputBindingDescription vb{0, sizeof(SceneVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription va[6] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SceneVertex, pos)},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SceneVertex, uv)},
            {2, 0, VK_FORMAT_R32_SFLOAT, offsetof(SceneVertex, shade)},
            {3, 0, VK_FORMAT_R32_UINT, offsetof(SceneVertex, color)},
            {4, 0, VK_FORMAT_R32_UINT, offsetof(SceneVertex, tex0)},
            {5, 0, VK_FORMAT_R32_UINT, offsetof(SceneVertex, flags)},
        };
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        if (model) { vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vb; vi.vertexAttributeDescriptionCount = 6; vi.pVertexAttributeDescriptions = va; }
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        ia.topology = model ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = 1; vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthTestEnable = model; ds.depthWriteEnable = depth_write;
        ds.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL; // reversed depth
        VkPipelineColorBlendAttachmentState cb{};
        cb.colorWriteMask = 0xf;
        if (blend) {
            cb.blendEnable = VK_TRUE;
            cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cb.colorBlendOp = VK_BLEND_OP_ADD;
            cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cb.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        cbs.attachmentCount = 1; cbs.pAttachments = &cb;
        VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dys{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dys.dynamicStateCount = 2; dys.pDynamicStates = dyn;
        VkFormat cf = COLOR_FMT;
        VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &cf; ri.depthAttachmentFormat = DEPTH_FMT;
        VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        gp.pNext = &ri;
        gp.stageCount = 2; gp.pStages = st;
        gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia; gp.pViewportState = &vp;
        gp.pRasterizationState = &rs; gp.pMultisampleState = &ms; gp.pDepthStencilState = &ds;
        gp.pColorBlendState = &cbs; gp.pDynamicState = &dys;
        gp.layout = model ? model_layout : layer_layout;
        return vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gp, nullptr, &out) == VK_SUCCESS;
    };
    bool ok = build(true, false, true, pipe_opaque) && build(true, true, false, pipe_alpha) && build(false, true, false, pipe_layer);
    vkDestroyShaderModule(dev, mv, nullptr); vkDestroyShaderModule(dev, mf, nullptr);
    vkDestroyShaderModule(dev, lv, nullptr); vkDestroyShaderModule(dev, lf, nullptr);
    if (!ok) err = "Vulkan pipelines could not be created";
    return ok;
}

bool VkRenderer::create_ui_pipeline(std::string& err) {
    ui_atlas = make_image(ATLAS_W, ATLAS_H, 1, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    VkDescriptorSetLayoutBinding b{};
    b.binding = 0; b.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b.descriptorCount = 1; b.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo dl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount = 1; dl.pBindings = &b;
    vkCreateDescriptorSetLayout(dev, &dl, nullptr, &ui_dsl);
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets = 2; dp.poolSizeCount = 1; dp.pPoolSizes = &ps;
    vkCreateDescriptorPool(dev, &dp, nullptr, &ui_dpool);
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool = ui_dpool; da.descriptorSetCount = 1; da.pSetLayouts = &ui_dsl;
    vkAllocateDescriptorSets(dev, &da, &ui_dset);
    vkAllocateDescriptorSets(dev, &da, &bg_dset);
    VkDescriptorImageInfo ii{sampler_linear, ui_atlas.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstSet = ui_dset; w.dstBinding = 0; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii;
    vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);

    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(UiPC)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 1; pl.pSetLayouts = &ui_dsl; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pcr;
    vkCreatePipelineLayout(dev, &pl, nullptr, &ui_layout);

    VkShaderModule vs = shader(dev, ui_vert_spv, sizeof ui_vert_spv), fs = shader(dev, ui_frag_spv, sizeof ui_frag_spv);
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs; st[1].pName = "main";
    VkVertexInputBindingDescription vb{0, sizeof(UiVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[6] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, x)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, u)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(UiVertex, color)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(UiVertex, hw)},
        {4, 0, VK_FORMAT_R32_SFLOAT, offsetof(UiVertex, border)},
        {5, 0, VK_FORMAT_R32_UINT, offsetof(UiVertex, mode)},
    };
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vb; vi.vertexAttributeDescriptionCount = 6; vi.pVertexAttributeDescriptions = va;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    VkPipelineColorBlendAttachmentState cb{};
    cb.colorWriteMask = 0xf;
    cb.blendEnable = VK_TRUE;
    cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cb.colorBlendOp = VK_BLEND_OP_ADD;
    cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cb.alphaBlendOp = VK_BLEND_OP_ADD;
    VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cbs.attachmentCount = 1; cbs.pAttachments = &cb;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dys{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dys.dynamicStateCount = 2; dys.pDynamicStates = dyn;
    VkFormat cf = COLOR_FMT;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &cf; ri.depthAttachmentFormat = DEPTH_FMT;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    gp.pNext = &ri;
    gp.stageCount = 2; gp.pStages = st;
    gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia; gp.pViewportState = &vp;
    gp.pRasterizationState = &rs; gp.pMultisampleState = &ms; gp.pDepthStencilState = &ds;
    gp.pColorBlendState = &cbs; gp.pDynamicState = &dys;
    gp.layout = ui_layout;
    bool ok = vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gp, nullptr, &pipe_ui) == VK_SUCCESS;
    // the same for the background's own pass (no depth, no blending)
    ri.depthAttachmentFormat = VK_FORMAT_UNDEFINED;
    cb.blendEnable = VK_FALSE;
    ok = ok && vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gp, nullptr, &pipe_ui_bg) == VK_SUCCESS;
    vkDestroyShaderModule(dev, vs, nullptr);
    vkDestroyShaderModule(dev, fs, nullptr);
    if (!ok) err = "Vulkan UI pipeline could not be created";
    return ok;
}

void VkRenderer::set_ui_atlas(const uint32_t* rgba, int w, int h) {
    w = std::min(w, int(ATLAS_W)); h = std::min(h, int(ATLAS_H));
    pending_atlas.assign(rgba, rgba + size_t(w) * h);
    atlas_w = w; atlas_h = h;
    atlas_dirty = true;
}

void VkRenderer::create_targets() {
    color = make_image(uint32_t(settings.width), uint32_t(settings.height), 1, COLOR_FMT,
                       VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    depth = make_image(uint32_t(settings.width), uint32_t(settings.height), 1, DEPTH_FMT,
                       VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    // the menu's background: full resolution up to 1440 lines (beyond, it is
    // soft enough to scale; its noise is the menu's main GPU cost)
    float k = std::min(1.0f, 1440.0f / float(settings.height));
    bg_w = std::max(16, int(float(settings.width) * k));
    bg_h = std::max(16, int(float(settings.height) * k));
    bg_img = make_image(uint32_t(bg_w), uint32_t(bg_h), 1, COLOR_FMT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    if (bg_dset) {
        VkDescriptorImageInfo ii{sampler_linear, bg_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = bg_dset; w.dstBinding = 0; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii;
        vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);
    }
}

void VkRenderer::destroy_targets() { free_image(color); free_image(depth); free_image(bg_img); }

void VkRenderer::set_output(const RenderSettings& s) {
    if (s.width == settings.width && s.height == settings.height) { settings = s; return; }
    if (frame_pending) { vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX); frame_pending = false; }
    vkDeviceWaitIdle(dev);
    destroy_targets();
    settings = s;
    create_targets();
}

void VkRenderer::set_layers(const uint32_t* below, const uint32_t* above, int w) {
    pending_below.assign(below, below + w * 384);
    pending_above.assign(above, above + w * 384);
    layer_w = w;
    layers_dirty = true;
}

void VkRenderer::draw(const Scene* scene_p, Real3D* r_p, const UiFrame* ui) {
    if (frame_pending) { vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX); frame_pending = false; }
    // layer images (re)made at the needed width
    if (scene_p && layer_w > 0 && layer_w != layer_alloc_w) {
        vkDeviceWaitIdle(dev);
        for (auto& im : layer_img) free_image(im);
        for (auto& im : layer_img)
            im = make_image(uint32_t(layer_w), 384, 1, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        layer_alloc_w = layer_w;
        VkDescriptorImageInfo ii[3] = {
            {sampler_nearest, sheets.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {sampler_nearest, layer_img[0].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {sampler_nearest, layer_img[1].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        VkWriteDescriptorSet w[2]{};
        w[0].sType = w[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w[0].dstSet = dset; w[0].dstBinding = 0; w[0].descriptorCount = 1; w[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w[0].pImageInfo = &ii[0];
        w[1].dstSet = dset; w[1].dstBinding = 1; w[1].descriptorCount = 2; w[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w[1].pImageInfo = &ii[1];
        vkUpdateDescriptorSets(dev, 2, w, 0, nullptr);
        sheets_ready = false; // force the first layout transition with the new set
    }
    const bool game = scene_p && r_p && layer_alloc_w > 0;
    static const Scene empty_scene;
    const Scene& scene = game ? *scene_p : empty_scene;
    vkResetFences(dev, 1, &fence);

    // staging: texture sheet rows that changed, then the two layers, then the UI atlas
    bool any_tex = false;
    if (game) for (auto d : r_p->tex_dirty) if (d) { any_tex = true; break; }
    VkDeviceSize sheet_bytes = game && (any_tex || !sheets_ready) ? 2ull * 2048 * 1024 * 2 : 0;
    VkDeviceSize layer_bytes = game && layers_dirty ? 2ull * layer_w * 384 * 4 : 0;
    VkDeviceSize atlas_bytes = atlas_dirty ? VkDeviceSize(atlas_w) * atlas_h * 4 : 0;
    ensure_buffer(staging, sheet_bytes + layer_bytes + atlas_bytes + 16, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    uint8_t* sp = static_cast<uint8_t*>(staging.map);
    if (sheet_bytes) {
        memcpy(sp, r_p->texture_ram[0].data(), 2048 * 1024 * 2);
        memcpy(sp + 2048 * 1024 * 2, r_p->texture_ram[1].data(), 2048 * 1024 * 2);
        std::fill(r_p->tex_dirty.begin(), r_p->tex_dirty.end(), 0);
    }
    if (layer_bytes) {
        memcpy(sp + sheet_bytes, pending_below.data(), size_t(layer_w) * 384 * 4);
        memcpy(sp + sheet_bytes + size_t(layer_w) * 384 * 4, pending_above.data(), size_t(layer_w) * 384 * 4);
    }
    if (atlas_bytes) memcpy(sp + sheet_bytes + layer_bytes, pending_atlas.data(), size_t(atlas_bytes));
    // vertices: opaque then alpha (the alpha triangles reversed: drawn last to first, as MAME)
    size_t nv = scene.opaque.size() + scene.alpha.size();
    ensure_buffer(vertices, std::max<size_t>(nv, 3) * sizeof(SceneVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    SceneVertex* vp = static_cast<SceneVertex*>(vertices.map);
    if (!scene.opaque.empty()) memcpy(vp, scene.opaque.data(), scene.opaque.size() * sizeof(SceneVertex));
    SceneVertex* ap = vp + scene.opaque.size();
    for (const auto& v : scene.viewports) {
        // reverse the order of this viewport's alpha triangles in place
        for (uint32_t t = 0; t < v.alpha_count / 3; t++)
            for (int k = 0; k < 3; k++)
                ap[v.first_alpha + t * 3 + k] = scene.alpha[v.first_alpha + v.alpha_count - 3 - t * 3 + k];
    }
    size_t ui_n = ui ? ui->verts.size() : 0;
    if (ui_n) {
        ensure_buffer(ui_vertices, ui_n * sizeof(UiVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        memcpy(ui_vertices.map, ui->verts.data(), ui_n * sizeof(UiVertex));
    }

    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkResetCommandBuffer(cmd, 0);
    vkBeginCommandBuffer(cmd, &bi);
    if (sheet_bytes) {
        barrier(cmd, sheets.img, sheets_ready ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, 2);
        VkBufferImageCopy c[2]{};
        for (int p = 0; p < 2; p++) {
            c[p].bufferOffset = VkDeviceSize(p) * 2048 * 1024 * 2;
            c[p].imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, uint32_t(p), 1};
            c[p].imageExtent = {2048, 1024, 1};
        }
        vkCmdCopyBufferToImage(cmd, staging.buf, sheets.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 2, c);
        barrier(cmd, sheets.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT, 2);
        sheets_ready = true;
    }
    if (layer_bytes) {
        for (int i = 0; i < 2; i++) {
            barrier(cmd, layer_img[i].img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
            VkBufferImageCopy c{};
            c.bufferOffset = sheet_bytes + VkDeviceSize(i) * layer_w * 384 * 4;
            c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            c.imageExtent = {uint32_t(layer_w), 384, 1};
            vkCmdCopyBufferToImage(cmd, staging.buf, layer_img[i].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
            barrier(cmd, layer_img[i].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        }
        layers_dirty = false;
    }
    if (atlas_bytes) {
        barrier(cmd, ui_atlas.img, atlas_ready ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy c{};
        c.bufferOffset = sheet_bytes + layer_bytes;
        c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        c.imageExtent = {uint32_t(atlas_w), uint32_t(atlas_h), 1};
        vkCmdCopyBufferToImage(cmd, staging.buf, ui_atlas.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
        barrier(cmd, ui_atlas.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        atlas_dirty = false;
        atlas_ready = true;
    }
    if (!atlas_ready) {
        barrier(cmd, ui_atlas.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
        atlas_ready = true;
    }
    if (!sheets_ready) { // nothing uploaded yet: still give the sheets a layout
        barrier(cmd, sheets.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT, 2);
        sheets_ready = true;
    }

    const bool bg = ui && ui->background > 0;
    if (bg) {
        // the background's own pass at its lower resolution
        barrier(cmd, bg_img.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
        VkRenderingAttachmentInfo ba{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        ba.imageView = bg_img.view; ba.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ba.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; ba.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo bri{VK_STRUCTURE_TYPE_RENDERING_INFO};
        bri.renderArea = {{0, 0}, {uint32_t(bg_w), uint32_t(bg_h)}};
        bri.layerCount = 1; bri.colorAttachmentCount = 1; bri.pColorAttachments = &ba;
        vkCmdBeginRendering(cmd, &bri);
        VkViewport bvp{0, 0, float(bg_w), float(bg_h), 0, 1};
        VkRect2D bsc{{0, 0}, {uint32_t(bg_w), uint32_t(bg_h)}};
        vkCmdSetViewport(cmd, 0, 1, &bvp);
        vkCmdSetScissor(cmd, 0, 1, &bsc);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_ui_bg);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_layout, 0, 1, &ui_dset, 0, nullptr);
        UiPC bpc{{float(settings.width), float(settings.height)}, ui->time, 0};
        vkCmdPushConstants(cmd, ui_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof bpc, &bpc);
        VkDeviceSize bz = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &ui_vertices.buf, &bz);
        vkCmdDraw(cmd, 6, 1, 0, 0);   // the first six vertices: the background quad
        vkCmdEndRendering(cmd);
        barrier(cmd, bg_img.img, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    }
    barrier(cmd, color.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    barrier(cmd, depth.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT,
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, 0, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT);

    VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    ca.imageView = color.view; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    ca.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    ca.clearValue.color = {{0, 0, 0, 1}};
    VkRenderingAttachmentInfo da{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    da.imageView = depth.view; da.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    da.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; da.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    da.clearValue.depthStencil = {0.0f, 0};
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
    ri.renderArea = {{0, 0}, {uint32_t(settings.width), uint32_t(settings.height)}};
    ri.layerCount = 1;
    ri.colorAttachmentCount = 1; ri.pColorAttachments = &ca; ri.pDepthAttachment = &da;
    vkCmdBeginRendering(cmd, &ri);

    const float W = float(settings.width), H = float(settings.height);
    // the 4:3 area the arcade picture fills, centred
    float area_w = std::min(W, H * 4.0f / 3.0f);
    float area_h = settings.widescreen ? H : std::min(H, W * 3.0f / 4.0f);
    if (!settings.widescreen) area_w = area_h * 4.0f / 3.0f;
    float ax = (W - area_w) * 0.5f, ay = (H - area_h) * 0.5f;
    float kx = area_w / 496.0f, ky = area_h / 384.0f;
    VkViewport full{0, 0, W, H, 0, 1};
    VkRect2D full_sc{{0, 0}, {uint32_t(settings.width), uint32_t(settings.height)}};
    vkCmdSetViewport(cmd, 0, 1, &full);
    vkCmdSetScissor(cmd, 0, 1, &full_sc);
    if (game) vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, model_layout, 0, 1, &dset, 0, nullptr);

    auto draw_layer = [&](int index) {
        // the layer image is layer_w wide around the 496 centre columns
        float lw = float(layer_w) * kx;
        float x0 = ax + area_w * 0.5f - lw * 0.5f, x1 = x0 + lw;
        LayerPC pc{{x0 / W * 2 - 1, ay / H * 2 - 1, x1 / W * 2 - 1, (ay + area_h) / H * 2 - 1}, {0, 0, 1, 1}, uint32_t(index)};
        // above layers stay 4:3 (HUD and text): only their 496 centre columns
        if (index == 1 && layer_w > 496) {
            float m = (float(layer_w) - 496.0f) * 0.5f / float(layer_w);
            pc.uv[0] = m; pc.uv[2] = 1 - m;
            pc.rect[0] = ax / W * 2 - 1; pc.rect[2] = (ax + area_w) / W * 2 - 1;
        }
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_layer);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layer_layout, 0, 1, &dset, 0, nullptr);
        vkCmdPushConstants(cmd, layer_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
        vkCmdDraw(cmd, 4, 1, 0, 0);
    };
    if (game) draw_layer(0);

    VkDeviceSize zero = 0;
    if (game) vkCmdBindVertexBuffers(cmd, 0, 1, &vertices.buf, &zero);
    int last_pri = -1;
    for (const auto& v : scene.viewports) {
        if (v.priority != last_pri) {
            // each priority starts with a cleared depth buffer (MAME)
            VkClearAttachment cl{VK_IMAGE_ASPECT_DEPTH_BIT, 0, {}};
            cl.clearValue.depthStencil = {0.0f, 0};
            VkClearRect rect{{{0, 0}, {uint32_t(settings.width), uint32_t(settings.height)}}, 0, 1};
            vkCmdClearAttachments(cmd, 1, &cl, 1, &rect);
            last_pri = v.priority;
        }
        float vx = ax + v.x * kx, vy = ay + v.y * ky, vw = v.w * kx, vh = v.h * ky;
        float sx = v.sx;
        if (settings.widescreen && v.x <= 1.0f && v.x + v.w >= 495.0f && W > area_w + 1) {
            // a full-screen viewport fills the wide picture with the same scale at the centre
            sx *= vw / W;
            vx = 0; vw = W;
        }
        VkViewport vpt{vx, vy, vw, vh, 0, 1};
        vkCmdSetViewport(cmd, 0, 1, &vpt);
        int sx0 = std::max(0, int(vx)), sy0 = std::max(0, int(vy));
        VkRect2D sc{{sx0, sy0}, {uint32_t(std::max(0, std::min(int(W), int(vx + vw + 0.5f)) - sx0)),
                                 uint32_t(std::max(0, std::min(int(H), int(vy + vh + 0.5f)) - sy0))}};
        vkCmdSetScissor(cmd, 0, 1, &sc);
        float pc[12] = {sx, v.sy, 1.0f, 0.0f, v.fog[0], v.fog[1], v.fog[2], v.fog_ambient, v.fog_density, v.fog_start, 0.0f, 0.0f};
        if (getenv("BASS_NO_FOG")) pc[8] = pc[9] = 0; // debug
        vkCmdPushConstants(cmd, model_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, pc);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, model_layout, 0, 1, &dset, 0, nullptr);
        if (v.opaque_count) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_opaque);
            vkCmdDraw(cmd, v.opaque_count, 1, v.first_opaque, 0);
        }
        if (v.alpha_count) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_alpha);
            vkCmdDraw(cmd, v.alpha_count, 1, uint32_t(scene.opaque.size()) + v.first_alpha, 0);
        }
    }
    vkCmdSetViewport(cmd, 0, 1, &full);
    vkCmdSetScissor(cmd, 0, 1, &full_sc);
    if (game) draw_layer(1);
    if (ui_n) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_ui);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_layout, 0, 1, &ui_dset, 0, nullptr);
        UiPC pc{{W, H}, ui->time, 0};
        vkCmdPushConstants(cmd, ui_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
        vkCmdBindVertexBuffers(cmd, 0, 1, &ui_vertices.buf, &zero);
        uint32_t first = 0;
        if (bg) {
            // vertices 6-11: the background picture scaled up (textured)
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_layout, 0, 1, &bg_dset, 0, nullptr);
            vkCmdDraw(cmd, 6, 1, 6, 0);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_layout, 0, 1, &ui_dset, 0, nullptr);
            first = 12;
        }
        if (ui_n > first) vkCmdDraw(cmd, uint32_t(ui_n) - first, 1, first, 0);
    }
    vkCmdEndRendering(cmd);
    barrier(cmd, color.img, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
    VKCHECK(vkQueueSubmit(queue, 1, &si, fence));
    frame_pending = true;
}

void VkRenderer::read_back(std::vector<uint32_t>& rgba) {
    if (frame_pending) { vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX); frame_pending = false; }
    VkDeviceSize bytes = VkDeviceSize(settings.width) * settings.height * 4;
    ensure_buffer(readback, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    vkResetFences(dev, 1, &fence);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkResetCommandBuffer(cmd, 0);
    vkBeginCommandBuffer(cmd, &bi);
    VkBufferImageCopy c{};
    c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    c.imageExtent = {uint32_t(settings.width), uint32_t(settings.height), 1};
    vkCmdCopyImageToBuffer(cmd, color.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &c);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
    vkQueueSubmit(queue, 1, &si, fence);
    vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX);
    rgba.resize(size_t(settings.width) * settings.height);
    memcpy(rgba.data(), readback.map, bytes);
}

// ---- window

bool VkRenderer::attach_surface(VkSurfaceKHR s, int w, int h, std::string& err) {
    surface = s;
    VkBool32 ok = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(phys, qfamily, surface, &ok);
    if (!ok) { err = "the GPU cannot present to this window"; return false; }
    create_swapchain(w, h);
    return swapchain != VK_NULL_HANDLE;
}

void VkRenderer::create_swapchain(int w, int h) {
    VkSurfaceCapabilitiesKHR caps;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys, surface, &caps);
    uint32_t n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> fmts(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &n, fmts.data());
    VkSurfaceFormatKHR f = fmts[0];
    for (auto& x : fmts)
        if ((x.format == VK_FORMAT_B8G8R8A8_UNORM || x.format == VK_FORMAT_R8G8B8A8_UNORM) && x.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { f = x; break; }
    sc_format = f.format;
    VkExtent2D ext = caps.currentExtent;
    if (ext.width == UINT32_MAX) ext = {uint32_t(w), uint32_t(h)};
    ext.width = std::clamp(ext.width, caps.minImageExtent.width, caps.maxImageExtent.width);
    ext.height = std::clamp(ext.height, caps.minImageExtent.height, caps.maxImageExtent.height);
    if (ext.width == 0 || ext.height == 0) { swapchain_bad = true; return; }
    sc_extent = ext;
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = surface;
    ci.minImageCount = std::max(caps.minImageCount, 2u);
    if (caps.maxImageCount) ci.minImageCount = std::min(ci.minImageCount, caps.maxImageCount);
    ci.imageFormat = f.format; ci.imageColorSpace = f.colorSpace;
    ci.imageExtent = ext; ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    ci.clipped = VK_TRUE;
    ci.oldSwapchain = swapchain;
    VkSwapchainKHR sc;
    if (vkCreateSwapchainKHR(dev, &ci, nullptr, &sc) != VK_SUCCESS) { swapchain_bad = true; return; }
    if (swapchain) vkDestroySwapchainKHR(dev, swapchain, nullptr);
    swapchain = sc;
    vkGetSwapchainImagesKHR(dev, swapchain, &n, nullptr);
    sc_images.resize(n);
    vkGetSwapchainImagesKHR(dev, swapchain, &n, sc_images.data());
    swapchain_bad = false;
}

void VkRenderer::destroy_swapchain() {
    if (swapchain) vkDestroySwapchainKHR(dev, swapchain, nullptr);
    swapchain = VK_NULL_HANDLE;
    sc_images.clear();
}

void VkRenderer::resize_swapchain(int w, int h) { want_w = w; want_h = h; swapchain_bad = true; }

void VkRenderer::present() {
    if (!surface) return;
    if (frame_pending) { vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX); frame_pending = false; }
    if (swapchain_bad) {
        vkDeviceWaitIdle(dev);
        create_swapchain(want_w ? want_w : settings.width, want_h ? want_h : settings.height);
        if (swapchain_bad) return;
    }
    uint32_t idx = 0;
    VkResult ar = vkAcquireNextImageKHR(dev, swapchain, UINT64_MAX, sem_acquire, VK_NULL_HANDLE, &idx);
    if (ar == VK_ERROR_OUT_OF_DATE_KHR) { swapchain_bad = true; return; }
    vkResetFences(dev, 1, &fence);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkResetCommandBuffer(cmd, 0);
    vkBeginCommandBuffer(cmd, &bi);
    VkImage img = sc_images[idx];
    barrier(cmd, img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    VkClearColorValue black{{0, 0, 0, 1}};
    VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(cmd, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &rng);
    barrier(cmd, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    // fit the picture into the window, keeping its aspect
    float sw = float(sc_extent.width), sh = float(sc_extent.height);
    float scale = std::min(sw / float(settings.width), sh / float(settings.height));
    int dw = int(float(settings.width) * scale), dh = int(float(settings.height) * scale);
    int dx = (int(sw) - dw) / 2, dy = (int(sh) - dh) / 2;
    VkImageBlit b{};
    b.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    b.srcOffsets[1] = {settings.width, settings.height, 1};
    b.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    b.dstOffsets[0] = {dx, dy, 0};
    b.dstOffsets[1] = {dx + dw, dy + dh, 1};
    vkCmdBlitImage(cmd, color.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b, VK_FILTER_LINEAR);
    barrier(cmd, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_ASPECT_COLOR_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0);
    vkEndCommandBuffer(cmd);
    VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = 1; si.pWaitSemaphores = &sem_acquire; si.pWaitDstStageMask = &wait;
    si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
    si.signalSemaphoreCount = 1; si.pSignalSemaphores = &sem_done;
    vkQueueSubmit(queue, 1, &si, fence);
    frame_pending = true;
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &sem_done;
    pi.swapchainCount = 1; pi.pSwapchains = &swapchain; pi.pImageIndices = &idx;
    VkResult pr = vkQueuePresentKHR(queue, &pi);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) swapchain_bad = true;
}

void VkRenderer::shutdown() {
    if (!dev) return;
    vkDeviceWaitIdle(dev);
    destroy_swapchain();
    destroy_targets();
    free_image(sheets);
    for (auto& im : layer_img) free_image(im);
    free_buffer(staging); free_buffer(vertices); free_buffer(readback); free_buffer(ui_vertices);
    free_image(ui_atlas);
    vkDestroyPipeline(dev, pipe_ui, nullptr);
    vkDestroyPipeline(dev, pipe_ui_bg, nullptr);
    vkDestroyPipelineLayout(dev, ui_layout, nullptr);
    vkDestroyDescriptorPool(dev, ui_dpool, nullptr);
    vkDestroyDescriptorSetLayout(dev, ui_dsl, nullptr);
    vkDestroySampler(dev, sampler_linear, nullptr);
    vkDestroyPipeline(dev, pipe_opaque, nullptr);
    vkDestroyPipeline(dev, pipe_alpha, nullptr);
    vkDestroyPipeline(dev, pipe_layer, nullptr);
    vkDestroyPipelineLayout(dev, model_layout, nullptr);
    vkDestroyPipelineLayout(dev, layer_layout, nullptr);
    vkDestroyDescriptorPool(dev, dpool, nullptr);
    vkDestroyDescriptorSetLayout(dev, dsl, nullptr);
    vkDestroySampler(dev, sampler_nearest, nullptr);
    vkDestroySemaphore(dev, sem_acquire, nullptr);
    vkDestroySemaphore(dev, sem_done, nullptr);
    vkDestroyFence(dev, fence, nullptr);
    vkDestroyCommandPool(dev, pool, nullptr);
    vkDestroyDevice(dev, nullptr);
    dev = VK_NULL_HANDLE;
    if (surface) vkDestroySurfaceKHR(inst, surface, nullptr);
    vkDestroyInstance(inst, nullptr);
}

} // namespace m3
