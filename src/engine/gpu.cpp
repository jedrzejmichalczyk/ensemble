#include "engine/gpu.h"
#include <stb_image_write.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifndef SDL_GPU_SHADERFORMAT_WGSL       // new in SDL 3.6
#define SDL_GPU_SHADERFORMAT_WGSL 0
#endif

namespace engine {
namespace {

// The shader languages we ship, the best first.
struct Language { SDL_GPUShaderFormat format; const char *ending, *entry; };
constexpr Language kLanguages[] = {
    {SDL_GPU_SHADERFORMAT_SPIRV, ".spv", "main"},
    {SDL_GPU_SHADERFORMAT_MSL, ".msl", "main0"},        // SPIRV-Cross renames main, which MSL reserves
    {SDL_GPU_SHADERFORMAT_WGSL, ".wgsl", "main"}};

const Language& language(SDL_GPUDevice* device) {
    for (const Language& l : kLanguages)
        if (SDL_GetGPUShaderFormats(device) & l.format) return l;
    fail("The graphics device reads none of our shaders.");
}

}  // namespace

void fail(const char* what) {
    const std::string msg = std::string(what) + "\n\n" + SDL_GetError();
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", msg.c_str());
    if (SDL_WasInit(SDL_INIT_VIDEO)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Ensemble", msg.c_str(), nullptr);
    std::exit(1);
}

std::string dataPath(const std::string& relative) {
    const char* base = SDL_GetBasePath();
    return std::string(base ? base : "") + "data/" + relative;
}

std::vector<uint8_t> readData(const std::string& relative) {
    size_t size = 0;
    void* p = SDL_LoadFile(dataPath(relative).c_str(), &size);
    if (!p) fail(("Missing game file: " + relative).c_str());
    std::vector<uint8_t> out(static_cast<uint8_t*>(p), static_cast<uint8_t*>(p) + size);
    SDL_free(p);
    return out;
}

bool savePng(const std::string& path, uint32_t w, uint32_t h, const uint8_t* rgba) {
    return stbi_write_png(path.c_str(), static_cast<int>(w), static_cast<int>(h), 4, rgba, static_cast<int>(w * 4)) != 0;
}

Gpu::Gpu(SDL_Window* window, bool vsync) : window_(window) {
    const bool debug = SDL_getenv("ENSEMBLE_GPU_DEBUG") != nullptr;
    device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_WGSL, debug, nullptr);
    if (!device_) fail("No usable graphics device. Ensemble needs a GPU with Vulkan or Metal and an up-to-date driver.");
    if (!window_) return;
    if (!SDL_ClaimWindowForGPUDevice(device_, window_)) fail("Could not attach the graphics device to the window.");
    if (!vsync && SDL_WindowSupportsGPUPresentMode(device_, window_, SDL_GPU_PRESENTMODE_IMMEDIATE))
        SDL_SetGPUSwapchainParameters(device_, window_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_IMMEDIATE);
}

Gpu::~Gpu() {
    SDL_WaitForGPUIdle(device_);
    for (auto* p : pipelines_) SDL_ReleaseGPUGraphicsPipeline(device_, p);
    for (auto* s : samplers_) SDL_ReleaseGPUSampler(device_, s);
    if (window_) SDL_ReleaseWindowFromGPUDevice(device_, window_);
    SDL_DestroyGPUDevice(device_);
}

SDL_GPUShader* Gpu::shader(const char* name, SDL_GPUShaderStage stage, int samplers, int uniforms) {
    const Language& l = language(device_);
    const auto code = readData(std::string("shaders/") + name + l.ending);
    SDL_GPUShaderCreateInfo info{};
    info.code = code.data();
    info.code_size = code.size();
    info.entrypoint = l.entry;
    info.format = l.format;
    info.stage = stage;
    info.num_samplers = static_cast<Uint32>(samplers);
    info.num_uniform_buffers = static_cast<Uint32>(uniforms);
    SDL_GPUShader* s = SDL_CreateGPUShader(device_, &info);
    if (!s) fail(name);
    return s;
}

SDL_GPUGraphicsPipeline* Gpu::pipeline(const PipelineDesc& d) {
    SDL_GPUShader* vs = shader(d.vert, SDL_GPU_SHADERSTAGE_VERTEX, d.vertSamplers, d.vertUniforms);
    SDL_GPUShader* fs = shader(d.frag ? d.frag : "empty.frag", SDL_GPU_SHADERSTAGE_FRAGMENT,
                               d.frag ? d.fragSamplers : 0, d.frag ? d.fragUniforms : 0);
    SDL_GPUColorTargetDescription color{};
    color.format = d.color;
    if (d.blend) {  // premultiplied alpha
        color.blend_state.enable_blend = true;
        color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        color.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        color.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        if (d.keepAlpha) {
            color.blend_state.enable_color_write_mask = true;
            color.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B;
        }
    }
    const bool depth = d.depth != SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vs;
    info.fragment_shader = fs;
    info.vertex_input_state.vertex_buffer_descriptions = d.buffers.data();
    info.vertex_input_state.num_vertex_buffers = static_cast<Uint32>(d.buffers.size());
    info.vertex_input_state.vertex_attributes = d.attributes.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(d.attributes.size());
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.cull_mode = d.cull;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    info.rasterizer_state.enable_depth_clip = true;
    info.rasterizer_state.enable_depth_bias = d.depthBias != 0 || d.slopeBias != 0;
    info.rasterizer_state.depth_bias_constant_factor = d.depthBias;
    info.rasterizer_state.depth_bias_slope_factor = d.slopeBias;
    info.multisample_state.sample_count = d.samples;
    info.depth_stencil_state.enable_depth_test = depth && d.depthTest;
    info.depth_stencil_state.enable_depth_write = depth && d.depthWrite;
    info.depth_stencil_state.compare_op = d.behind ? SDL_GPU_COMPAREOP_GREATER : SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    info.target_info.color_target_descriptions = &color;
    info.target_info.num_color_targets = d.color == SDL_GPU_TEXTUREFORMAT_INVALID ? 0 : 1;
    info.target_info.depth_stencil_format = d.depth;
    info.target_info.has_depth_stencil_target = depth;
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(device_, &info);
    if (!p) fail(d.vert);
    SDL_ReleaseGPUShader(device_, vs);
    SDL_ReleaseGPUShader(device_, fs);
    pipelines_.push_back(p);
    return p;
}

SDL_GPUSampler* Gpu::sampler(SDL_GPUFilter filter, SDL_GPUSamplerAddressMode mode, bool compare) {
    SDL_GPUSamplerCreateInfo info{};
    if (compare && language(device_).format == SDL_GPU_SHADERFORMAT_WGSL) {   // SDL cannot compare there yet: see lightAt in surface.glsl
        compare = false;
        filter = SDL_GPU_FILTER_NEAREST;
    }
    info.min_filter = info.mag_filter = filter;
    info.address_mode_u = info.address_mode_v = info.address_mode_w = mode;
    info.enable_compare = compare;
    info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    SDL_GPUSampler* s = SDL_CreateGPUSampler(device_, &info);
    if (!s) fail("sampler");
    samplers_.push_back(s);
    return s;
}

Texture Gpu::texture(SDL_GPUTextureFormat format, uint32_t w, uint32_t h, SDL_GPUTextureUsageFlags usage, SDL_GPUSampleCount samples) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = w;
    info.height = h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = samples;
    Texture t{SDL_CreateGPUTexture(device_, &info), w, h};
    if (!t.handle) fail("texture");
    return t;
}

void Gpu::release(Texture& t) {
    if (t.handle) SDL_ReleaseGPUTexture(device_, t.handle);
    t = {};
}

void Gpu::upload(const Texture& t, const void* pixels, uint32_t bytesPerPixel) {
    const uint32_t bytes = t.w * t.h * bytesPerPixel;
    SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(device_, &info);
    void* dst = tb ? SDL_MapGPUTransferBuffer(device_, tb, false) : nullptr;
    if (!dst) fail("texture upload");
    std::memcpy(dst, pixels, bytes);
    SDL_UnmapGPUTransferBuffer(device_, tb);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src{tb, 0, t.w, t.h};
    SDL_GPUTextureRegion dstRegion{};
    dstRegion.texture = t.handle;
    dstRegion.w = t.w;
    dstRegion.h = t.h;
    dstRegion.d = 1;
    SDL_UploadToGPUTexture(pass, &src, &dstRegion, true);
    SDL_EndGPUCopyPass(pass);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, tb);
}

SDL_GPUBuffer* Gpu::vertexBuffer(const void* data, uint32_t bytes, bool indices) {
    SDL_GPUBufferCreateInfo info{indices ? SDL_GPU_BUFFERUSAGE_INDEX : SDL_GPU_BUFFERUSAGE_VERTEX, bytes, 0};
    SDL_GPUBuffer* b = SDL_CreateGPUBuffer(device_, &info);
    SDL_GPUTransferBufferCreateInfo tinfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(device_, &tinfo);
    void* dst = b && tb ? SDL_MapGPUTransferBuffer(device_, tb, false) : nullptr;
    if (!dst) fail("vertex buffer");
    std::memcpy(dst, data, bytes);
    SDL_UnmapGPUTransferBuffer(device_, tb);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation src{tb, 0};
    SDL_GPUBufferRegion region{b, 0, bytes};
    SDL_UploadToGPUBuffer(pass, &src, &region, false);
    SDL_EndGPUCopyPass(pass);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, tb);
    return b;
}

std::vector<uint8_t> Gpu::readback(const Texture& t) {
    const uint32_t bytes = t.w * t.h * 4;
    SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(device_, &info);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{};
    src.texture = t.handle;
    src.w = t.w;
    src.h = t.h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{tb, 0, t.w, t.h};
    SDL_DownloadFromGPUTexture(pass, &src, &dst);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(device_, true, &fence, 1);
    SDL_ReleaseGPUFence(device_, fence);
    std::vector<uint8_t> out(bytes);
    const void* p = SDL_MapGPUTransferBuffer(device_, tb, false);
    if (!p) fail("readback");
    std::memcpy(out.data(), p, bytes);
    SDL_UnmapGPUTransferBuffer(device_, tb);
    SDL_ReleaseGPUTransferBuffer(device_, tb);
    return out;
}

StreamBuffer::~StreamBuffer() {
    if (buffer_) SDL_ReleaseGPUBuffer(gpu_.device(), buffer_);
    if (transfer_) SDL_ReleaseGPUTransferBuffer(gpu_.device(), transfer_);
}

void StreamBuffer::write(SDL_GPUCopyPass* pass, const void* data, uint32_t bytes) {
    SDL_GPUDevice* dev = gpu_.device();
    if (bytes > capacity_ || !buffer_) {
        if (buffer_) SDL_ReleaseGPUBuffer(dev, buffer_);
        if (transfer_) SDL_ReleaseGPUTransferBuffer(dev, transfer_);
        capacity_ = std::max(bytes + bytes / 2, 65536u);
        SDL_GPUBufferCreateInfo info{SDL_GPU_BUFFERUSAGE_VERTEX, capacity_, 0};
        SDL_GPUTransferBufferCreateInfo tinfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, capacity_, 0};
        buffer_ = SDL_CreateGPUBuffer(dev, &info);
        transfer_ = SDL_CreateGPUTransferBuffer(dev, &tinfo);
        if (!buffer_ || !transfer_) fail("stream buffer");
    }
    if (!bytes) return;
    void* dst = SDL_MapGPUTransferBuffer(dev, transfer_, true);
    if (!dst) fail("stream buffer map");
    std::memcpy(dst, data, bytes);
    SDL_UnmapGPUTransferBuffer(dev, transfer_);
    SDL_GPUTransferBufferLocation src{transfer_, 0};
    SDL_GPUBufferRegion region{buffer_, 0, bytes};
    SDL_UploadToGPUBuffer(pass, &src, &region, true);
}

}  // namespace engine
