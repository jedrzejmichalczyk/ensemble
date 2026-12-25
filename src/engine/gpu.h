// Thin layer over SDL_GPU (Vulkan, Metal, and WebGPU in a browser). Owns the device and hides upload boilerplate.
#pragma once
#include <SDL3/SDL.h>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace engine {

[[noreturn]] void fail(const char* what);  // shows SDL's reason to the player and exits

struct Texture {
    SDL_GPUTexture* handle = nullptr;
    uint32_t w = 0, h = 0;
};

struct PipelineDesc {
    const char* vert = nullptr;
    const char* frag = nullptr;  // null: depth only
    int vertSamplers = 0, fragSamplers = 0;
    int vertUniforms = 1, fragUniforms = 1;
    std::span<const SDL_GPUVertexBufferDescription> buffers;
    std::span<const SDL_GPUVertexAttribute> attributes;
    SDL_GPUTextureFormat color = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUTextureFormat depth = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUCullMode cull = SDL_GPU_CULLMODE_BACK;
    bool blend = false, depthTest = true, depthWrite = true, keepAlpha = false;
    bool behind = false;         // paints only where something else is nearer
    float depthBias = 0, slopeBias = 0;
};

class Gpu {
public:
    Gpu(SDL_Window* window, bool vsync);  // window may be null for off-screen rendering
    ~Gpu();
    Gpu(const Gpu&) = delete;
    Gpu& operator=(const Gpu&) = delete;

    SDL_GPUDevice* device() const { return device_; }
    SDL_Window* window() const { return window_; }
    const char* driver() const { return SDL_GetGPUDeviceDriver(device_); }

    SDL_GPUGraphicsPipeline* pipeline(const PipelineDesc& d);
    SDL_GPUSampler* sampler(SDL_GPUFilter filter, SDL_GPUSamplerAddressMode mode, bool compare = false);

    Texture texture(SDL_GPUTextureFormat format, uint32_t w, uint32_t h, SDL_GPUTextureUsageFlags usage,
                    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1);
    void upload(const Texture& t, const void* pixels, uint32_t bytesPerPixel);
    void release(Texture& t);

    SDL_GPUBuffer* vertexBuffer(const void* data, uint32_t bytes, bool indices = false);  // immutable
    std::vector<uint8_t> readback(const Texture& t);                // RGBA8 only; stalls

private:
    SDL_GPUShader* shader(const char* name, SDL_GPUShaderStage stage, int samplers, int uniforms);
    SDL_Window* window_;
    SDL_GPUDevice* device_;
    std::vector<SDL_GPUGraphicsPipeline*> pipelines_;
    std::vector<SDL_GPUSampler*> samplers_;
};

// A vertex buffer refilled every frame.
class StreamBuffer {
public:
    explicit StreamBuffer(Gpu& gpu) : gpu_(gpu) {}
    ~StreamBuffer();
    StreamBuffer(const StreamBuffer&) = delete;
    StreamBuffer& operator=(const StreamBuffer&) = delete;
    void write(SDL_GPUCopyPass* pass, const void* data, uint32_t bytes);
    SDL_GPUBuffer* handle() const { return buffer_; }

private:
    Gpu& gpu_;
    SDL_GPUBuffer* buffer_ = nullptr;
    SDL_GPUTransferBuffer* transfer_ = nullptr;
    uint32_t capacity_ = 0;
};

std::string dataPath(const std::string& relative);
std::vector<uint8_t> readData(const std::string& relative);
bool savePng(const std::string& path, uint32_t w, uint32_t h, const uint8_t* rgba);

}  // namespace engine
