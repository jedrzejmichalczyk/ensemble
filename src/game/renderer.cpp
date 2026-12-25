#include "game/renderer.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <span>
#include "game/fuzz.h"
#include "game/soil.h"

namespace game {
using engine::Gpu, engine::Texture, engine::StreamBuffer, engine::Vertex, engine::UiVertex, engine::fail;
using glm::vec2, glm::vec3, glm::vec4;
using sim::Map;

namespace {
constexpr auto kHdr = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
constexpr auto kDepth = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
constexpr uint32_t kShadowSize = 2048;

bool castsShadow(size_t m) { return m < static_cast<size_t>(M::TallReeds) && m != static_cast<size_t>(M::Flame) && m != static_cast<size_t>(M::Fish); }
bool isCrown(size_t m) { return m == static_cast<size_t>(M::PineCrown) || m == static_cast<size_t>(M::PineFar) || m == static_cast<size_t>(M::BirchCrown) || m == static_cast<size_t>(M::BirchFar); }
// Which shape throws the shadow of another: nobody counts needles in a shadow.
size_t shadowOf(size_t m) {
    switch (static_cast<M>(m)) {
        case M::Stump: return static_cast<size_t>(M::StumpFar);
        case M::PineTrunk: return static_cast<size_t>(M::PineTrunkFar);
        case M::PineCrown: return static_cast<size_t>(M::PineFar);
        case M::BirchCrown: return static_cast<size_t>(M::BirchFar);
        default: return m;
    }
}

// What a camera or the sun can see, as planes that look inwards.
struct Sight {
    std::array<vec4, 4> side;                           // left, right, below, above. Nothing is left out for being near or far
    explicit Sight(const glm::mat4& m) {
        const glm::mat4 r = glm::transpose(m);
        side = {r[3] + r[0], r[3] - r[0], r[3] + r[1], r[3] - r[1]};
        for (vec4& p : side) p /= glm::length(vec3(p));
    }
    bool meets(vec3 at, float radius) const {
        return std::all_of(side.begin(), side.end(), [&](const vec4& p) { return glm::dot(vec3(p), at) + p.w > -radius; });
    }
};

uint8_t byte(float v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }
}  // namespace

struct Renderer::Impl {
    Gpu& gpu;
    const Models& models;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_4;
    SDL_GPUGraphicsPipeline *shadow, *backdrop, *ground, *mesh, *water, *decal, *particle, *blur, *post, *ui, *person, *personShadow, *personOutline, *personBehind, *fuzz, *groundShadow, *air, *sky, *stage, *canvas, *portrait;
    SDL_GPUSampler *linear, *compare;
    SDL_GPUBuffer *meshVerts, *figureVerts, *figureIndices, *fuzzVerts;
    SDL_GPUBuffer *stageVerts = nullptr, *stageIndices = nullptr;
    uint32_t stageCount = 0, stageSerial = 0;
    struct Land { SDL_GPUBuffer* verts = nullptr; uint32_t count = 0; vec3 middle{0}; float radius = 0; };
    Soil soil;
    std::array<Land, static_cast<size_t>(Soil::kAcross) * Soil::kAcross + 1> land;     // field by field, and at last all the rock
    StreamBuffer instances, particles, uiVerts;
    Texture shadowMap, colorMs, depth, scene, bloomA, bloomB, wideA, wideB, haze, final;
    Texture sight, paint, heights, minimap, stagePaint;
    Texture sitterMs, sitterDepth, sitter, likeness;            // whoever sits for a portrait; and the sheet all portraits are kept on
    bool blank = true;                                          // that sheet
    std::vector<float> sightNow;
    std::array<vec4, static_cast<size_t>(M::Count)> ball{};     // around each shape: middle and radius

    Impl(Gpu& g, const sim::World& w, const Models& m) : gpu(g), models(m), soil(w.map()), instances(g), particles(g), uiVerts(g) {
        if (!SDL_GPUTextureSupportsSampleCount(g.device(), kHdr, samples) || !SDL_GPUTextureSupportsSampleCount(g.device(), kDepth, samples))
            samples = SDL_GPU_SAMPLECOUNT_1;
        makePipelines();
        const auto& v = m.builder.vertices();
        meshVerts = g.vertexBuffer(v.data(), static_cast<uint32_t>(v.size() * sizeof(Vertex)));
        for (size_t i = 0; i < ball.size(); ++i) {
            vec3 low(1e9f), high(-1e9f);
            const auto part = std::span(v).subspan(m.range[i].first, m.range[i].count);
            for (const Vertex& p : part) low = glm::min(low, p.pos), high = glm::max(high, p.pos);
            const vec3 mid = (low + high) * 0.5f;
            float r = 0;
            for (const Vertex& p : part) r = std::max(r, glm::distance(p.pos, mid));
            ball[i] = vec4(mid, r);
        }
        const Figures& f = m.figures;
        figureVerts = g.vertexBuffer(f.vertices.data(), static_cast<uint32_t>(f.vertices.size() * sizeof(engine::SkinVertex)));
        fuzzVerts = g.vertexBuffer(f.fuzz.data(), static_cast<uint32_t>(f.fuzz.size() * sizeof(engine::SkinVertex)));
        figureIndices = g.vertexBuffer(f.indices.data(), static_cast<uint32_t>(f.indices.size() * sizeof(uint32_t)), true);
        layGround(w, true);
        shadowMap = g.texture(kDepth, kShadowSize, kShadowSize, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        sight = g.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Map::N, Map::N, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        paint = g.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Map::N, Map::N, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        minimap = g.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Map::N, Map::N, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        likeness = g.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, engine::Ui::kSheet * 2, engine::Ui::kSheet, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        sightNow.assign(static_cast<size_t>(Map::N) * Map::N * 2, 0);
    }
    ~Impl() {
        for (Texture* t : {&shadowMap, &colorMs, &depth, &scene, &bloomA, &bloomB, &wideA, &wideB, &haze, &final, &sight, &paint, &heights, &minimap, &stagePaint, &sitterMs, &sitterDepth, &sitter, &likeness}) gpu.release(*t);
        SDL_ReleaseGPUBuffer(gpu.device(), meshVerts);
        for (SDL_GPUBuffer* b : {figureVerts, figureIndices, fuzzVerts, stageVerts, stageIndices}) if (b) SDL_ReleaseGPUBuffer(gpu.device(), b);
        for (const Land& l : land) if (l.verts) SDL_ReleaseGPUBuffer(gpu.device(), l.verts);
    }

    void setStage(const Stage& s) {
        if (s.serial == stageSerial) return;
        for (SDL_GPUBuffer* b : {stageVerts, stageIndices}) if (b) SDL_ReleaseGPUBuffer(gpu.device(), b);     // once the pictures that use it are done
        stageVerts = gpu.vertexBuffer(s.vertices.data(), static_cast<uint32_t>(s.vertices.size() * sizeof(StageVertex)));
        stageIndices = gpu.vertexBuffer(s.indices.data(), static_cast<uint32_t>(s.indices.size() * sizeof(uint32_t)), true);
        stageCount = static_cast<uint32_t>(s.indices.size());
        if (!stagePaint.handle) stagePaint = gpu.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Map::N, Map::N, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        gpu.upload(stagePaint, s.paint.data(), 4);
        stageSerial = s.serial;
    }

    SDL_GPUTextureFormat outputFormat() const {
        return gpu.window() ? SDL_GetGPUSwapchainTextureFormat(gpu.device(), gpu.window()) : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }

    void makePipelines() {
        linear = gpu.sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
        compare = gpu.sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, true);

        const SDL_GPUVertexBufferDescription meshBuffers[] = {
            {0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, sizeof(Instance), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
        const SDL_GPUVertexAttribute meshAttrs[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, offsetof(Vertex, normal)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(Vertex, grain)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, color)},
            {4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Instance, row0)},
            {5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Instance, row1)},
            {6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Instance, row2)},
            {7, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Instance, tint)},
            {8, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Instance, params)}};
        const SDL_GPUVertexBufferDescription groundBuffers[] = {{0, sizeof(GroundVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}};
        const SDL_GPUVertexAttribute groundAttrs[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(GroundVertex, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(GroundVertex, normal)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, offsetof(GroundVertex, foot)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, offsetof(GroundVertex, dug)}};
        static_assert(sizeof(Particle) == 48);
        const SDL_GPUVertexBufferDescription particleBuffers[] = {{0, sizeof(Particle), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
        const SDL_GPUVertexAttribute particleAttrs[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Particle, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Particle, color)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Particle, shape)}};
        const SDL_GPUVertexBufferDescription uiBuffers[] = {{0, sizeof(UiVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}};
        const SDL_GPUVertexAttribute uiAttrs[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(UiVertex, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(UiVertex, uv)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(UiVertex, color)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(UiVertex, shape)}};

        shadow = gpu.pipeline({.vert = "shadow.vert", .frag = "shadow.frag", .fragSamplers = 0, .fragUniforms = 0, .buffers = meshBuffers, .attributes = meshAttrs, .depth = kDepth,
                               .cull = SDL_GPU_CULLMODE_NONE, .depthBias = 1.5f, .slopeBias = 1.5f});
        auto world = [&](engine::PipelineDesc d) {
            d.color = kHdr;
            d.depth = kDepth;
            d.samples = samples;
            d.keepAlpha = d.blend;
            return gpu.pipeline(d);
        };
        backdrop = world({.vert = "screen.vert", .frag = "backdrop.frag", .fragSamplers = 3, .vertUniforms = 0, .fragUniforms = 2,
                          .cull = SDL_GPU_CULLMODE_NONE, .depthTest = false, .depthWrite = false});
        sky = world({.vert = "screen.vert", .frag = "sky.frag", .fragSamplers = 0, .vertUniforms = 0, .fragUniforms = 2,
                     .cull = SDL_GPU_CULLMODE_NONE, .depthTest = false, .depthWrite = false});
        canvas = world({.vert = "screen.vert", .frag = "canvas.frag", .fragSamplers = 3, .vertUniforms = 0, .fragUniforms = 2,
                        .cull = SDL_GPU_CULLMODE_NONE, .depthTest = false, .depthWrite = false});
        const SDL_GPUVertexBufferDescription stageBuffers[] = {{0, sizeof(StageVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}};
        const SDL_GPUVertexAttribute stageAttrs[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(StageVertex, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(StageVertex, normal)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, offsetof(StageVertex, lit)}};
        stage = world({.vert = "stage.vert", .frag = "stage.frag", .fragSamplers = 4, .fragUniforms = 2, .buffers = stageBuffers, .attributes = stageAttrs,
                       .cull = SDL_GPU_CULLMODE_NONE});
        ground = world({.vert = "ground.vert", .frag = "ground.frag", .fragSamplers = 4, .buffers = groundBuffers, .attributes = groundAttrs});
        mesh = world({.vert = "mesh.vert", .frag = "mesh.frag", .fragSamplers = 3, .buffers = meshBuffers, .attributes = meshAttrs});
        const SDL_GPUVertexBufferDescription skinBuffers[] = {{0, sizeof(engine::SkinVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}};
        const SDL_GPUVertexAttribute skinAttrs[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(engine::SkinVertex, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, offsetof(engine::SkinVertex, normal)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(engine::SkinVertex, color)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(engine::SkinVertex, bone)},
            {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, offsetof(engine::SkinVertex, along)},
            {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(engine::SkinVertex, strand)},
            {6, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(engine::SkinVertex, flesh)}};
        static_assert(BoneCount == 41 && kMuscles == 28, "shaders/person.glsl counts them too");
        person = world({.vert = "person.vert", .frag = "person.frag", .fragSamplers = 3, .vertUniforms = 2, .fragUniforms = 2, .buffers = skinBuffers, .attributes = skinAttrs});
        personOutline = world({.vert = "person_outline.vert", .frag = "outline.frag", .fragSamplers = 3, .vertUniforms = 2, .buffers = skinBuffers, .attributes = skinAttrs,
                               .cull = SDL_GPU_CULLMODE_FRONT});
        personBehind = world({.vert = "person_behind.vert", .frag = "behind.frag", .fragSamplers = 3, .vertUniforms = 2, .fragUniforms = 2, .buffers = skinBuffers, .attributes = skinAttrs,
                              .blend = true, .depthWrite = false, .behind = true});
        SDL_GPUVertexBufferDescription hairBuffers[] = {skinBuffers[0]};
        hairBuffers[0].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
        fuzz = world({.vert = "fuzz.vert", .frag = "fuzz.frag", .fragSamplers = 3, .vertUniforms = 2, .fragUniforms = 2, .buffers = hairBuffers, .attributes = skinAttrs,
                      .cull = SDL_GPU_CULLMODE_NONE, .blend = true, .depthWrite = false});
        personShadow = gpu.pipeline({.vert = "person_shadow.vert", .vertUniforms = 2, .buffers = skinBuffers, .attributes = skinAttrs, .depth = kDepth,
                                     .cull = SDL_GPU_CULLMODE_NONE, .depthBias = 1.5f, .slopeBias = 1.5f});
        water = world({.vert = "water.vert", .frag = "water.frag", .fragSamplers = 4, .cull = SDL_GPU_CULLMODE_NONE, .blend = true, .depthWrite = false});
        decal = particle = world({.vert = "particle.vert", .frag = "particle.frag", .fragSamplers = 3, .buffers = particleBuffers,
                                  .attributes = particleAttrs, .cull = SDL_GPU_CULLMODE_NONE, .blend = true, .depthWrite = false});
        groundShadow = gpu.pipeline({.vert = "ground_shadow.vert", .buffers = groundBuffers, .attributes = groundAttrs, .depth = kDepth,
                                     .cull = SDL_GPU_CULLMODE_NONE, .depthBias = 2.0f, .slopeBias = 2.5f});
        air = gpu.pipeline({.vert = "screen.vert", .frag = "air.frag", .fragSamplers = 4, .vertUniforms = 0, .color = kHdr, .cull = SDL_GPU_CULLMODE_NONE});
        blur = gpu.pipeline({.vert = "screen.vert", .frag = "blur.frag", .fragSamplers = 1, .vertUniforms = 0, .color = kHdr, .cull = SDL_GPU_CULLMODE_NONE});
        post = gpu.pipeline({.vert = "screen.vert", .frag = "post.frag", .fragSamplers = 4, .vertUniforms = 0, .color = outputFormat(), .cull = SDL_GPU_CULLMODE_NONE});
        portrait = gpu.pipeline({.vert = "screen.vert", .frag = "portrait.frag", .fragSamplers = 1, .vertUniforms = 0, .fragUniforms = 2, .color = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, .cull = SDL_GPU_CULLMODE_NONE});
        ui = gpu.pipeline({.vert = "ui.vert", .frag = "ui.frag", .fragSamplers = 4, .vertUniforms = 1, .fragUniforms = 0, .buffers = uiBuffers,
                           .attributes = uiAttrs, .color = outputFormat(), .cull = SDL_GPU_CULLMODE_NONE, .blend = true});
    }

    // The rock once and for all; of the rest whatever people have dug at since the last time.
    void layGround(const sim::World& w, bool all) {
        std::vector<GroundVertex> v;
        auto lay = [&](Land& l) {
            if (l.verts) SDL_ReleaseGPUBuffer(gpu.device(), l.verts);       // once the pictures that use it are done
            l.verts = v.empty() ? nullptr : gpu.vertexBuffer(v.data(), static_cast<uint32_t>(v.size() * sizeof(GroundVertex)));
            l.count = static_cast<uint32_t>(v.size());
            vec3 low(1e9f), high(-1e9f);
            for (const GroundVertex& p : v) low = glm::min(low, p.pos), high = glm::max(high, p.pos);
            l.middle = (low + high) * 0.5f, l.radius = v.empty() ? 0 : glm::distance(low, high) * 0.5f;
        };
        if (all) soil.rock(v), lay(land.back());
        std::vector<int> fields = soil.changed(w);
        if (all) fields.resize(land.size() - 1), std::iota(fields.begin(), fields.end(), 0);
        for (const int f : fields) v.clear(), soil.build(w, f, v), lay(land[static_cast<size_t>(f)]);
        if (!all && !soil.sunk) return;
        const int n = Map::N;               // the water asks how deep it is
        std::vector<float> h(static_cast<size_t>(n + 1) * static_cast<size_t>(n + 1) * 4);
        for (int y = 0; y <= n; ++y)
            for (int x = 0; x <= n; ++x) h[static_cast<size_t>((y * (n + 1) + x) * 4)] = w.map().vertex(x, y).toFloat();
        if (all) heights = gpu.texture(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT, n + 1, n + 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        gpu.upload(heights, h.data(), 16);
    }
    void drawGround(SDL_GPURenderPass* pass, const Sight& from) const {
        for (const Land& l : land) {
            if (!l.count || !from.meets(l.middle, l.radius)) continue;
            const SDL_GPUBufferBinding b{l.verts, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &b, 1);
            SDL_DrawGPUPrimitives(pass, l.count, 1, 0, 0);
        }
    }

    void seat(glm::uvec2 s) {                       // room for somebody to sit in
        if (sitter.w >= s.x && sitter.h >= s.y && sitter.w <= s.x + 160 && sitter.h <= s.y + 160) return;
        for (Texture* t : {&sitterMs, &sitterDepth, &sitter}) gpu.release(*t);
        if (samples != SDL_GPU_SAMPLECOUNT_1) sitterMs = gpu.texture(kHdr, s.x, s.y, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, samples);
        sitterDepth = gpu.texture(kDepth, s.x, s.y, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, samples);
        sitter = gpu.texture(kHdr, s.x, s.y, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    }

    void resize(glm::uvec2 s) {
        if (scene.w == s.x && scene.h == s.y) return;
        for (Texture* t : {&colorMs, &depth, &scene, &bloomA, &bloomB, &wideA, &wideB, &haze, &final}) gpu.release(*t);
        const auto target = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        if (samples != SDL_GPU_SAMPLECOUNT_1) colorMs = gpu.texture(kHdr, s.x, s.y, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, samples);
        depth = gpu.texture(kDepth, s.x, s.y, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, samples);
        scene = gpu.texture(kHdr, s.x, s.y, target);
        const glm::uvec2 q = glm::max(s / 4u, glm::uvec2(1));
        bloomA = gpu.texture(kHdr, q.x, q.y, target);
        bloomB = gpu.texture(kHdr, q.x, q.y, target);
        const glm::uvec2 w = glm::max(s / 20u, glm::uvec2(1)), h = glm::max(s / 2u, glm::uvec2(1));
        wideA = gpu.texture(kHdr, w.x, w.y, target);
        wideB = gpu.texture(kHdr, w.x, w.y, target);
        haze = gpu.texture(kHdr, h.x, h.y, target);
        if (!gpu.window()) final = gpu.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, s.x, s.y, target);
    }
};

Renderer::Renderer(Gpu& gpu, const sim::World& w, const Models& models) : impl_(std::make_unique<Impl>(gpu, w, models)) {}
Renderer::~Renderer() { SDL_WaitForGPUIdle(impl_->gpu.device()); }

void Renderer::updateMaps(const sim::World& w, int player, bool reveal) {
    Impl& r = *impl_;
    r.layGround(w, false);
    const int n = Map::N;
    const size_t count = static_cast<size_t>(n) * n;
    std::vector<uint8_t> sight(count * 4), paint(count * 4), mini(count * 4);
    const Map& map = w.map();
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const sim::Tile t{x, y};
            const size_t i = static_cast<size_t>(Map::idx(t));
            const float want[2] = {reveal || w.visible(player, t) ? 1.0f : 0.0f, reveal || w.explored(player, t) ? 1.0f : 0.0f};
            for (size_t k = 0; k < 2; ++k) {  // ease in, so knowledge seeps rather than pops
                float& v = r.sightNow[i * 2 + k];
                v += (want[k] - v) * (reveal ? 1.0f : 0.25f);
                sight[i * 4 + k] = byte(v);
            }
            const auto& land = w.ground();
            sight[i * 4 + 2] = byte(static_cast<float>(land.ash[i]) / sim::kAshes * 1.3f);
            sight[i * 4 + 3] = 255;
            const sim::Entity* o = w.occupantOf(t);
            if (o && !reveal && w.secret(*o, player)) o = nullptr;
            paint[i * 4] = static_cast<uint8_t>(w.ground().worn[i] >> 8);
            paint[i * 4 + 1] = map.forest[i];
            paint[i * 4 + 2] = !o || sim::liesLow(o->type) ? 0 : sim::isBarrier(o->type) ? 120 : 255;
            paint[i * 4 + 3] = static_cast<uint8_t>(w.ground().snow[i] * 255 / sim::kDeepSnow);

            const float h = map.height(t).toFloat();
            vec3 c = h < 0 ? glm::mix(vec3(0.42f, 0.52f, 0.48f), vec3(0.16f, 0.26f, 0.30f), std::min(-h, 1.0f))
                           : glm::mix(vec3(0.62f, 0.55f, 0.32f), vec3(0.45f, 0.39f, 0.30f), std::clamp((h - 1.5f) / 3, 0.0f, 1.0f));
            if (o && o->type == sim::Type::Tree) c = {0.27f, 0.27f, 0.17f};
            if (o && o->type == sim::Type::BerryBush) c = {0.55f, 0.18f, 0.16f};
            if (o && o->type == sim::Type::Hazel) c = {0.62f, 0.45f, 0.18f};
            if (o && o->type == sim::Type::Flint) c = {0.75f, 0.74f, 0.70f};
            if (o && sim::isBuilding(o->type)) c = tribeColor(o->owner) * 1.2f;
            if (land.ash[i]) c = glm::mix(c, vec3(0.13f, 0.11f, 0.10f), std::min(1.0f, static_cast<float>(land.ash[i]) / sim::kAshes * 1.3f) * 0.8f);
            if (land.fire[i]) c = {1.3f, 0.45f, 0.10f};
            c = glm::mix(vec3(0.33f, 0.24f, 0.17f), c * glm::mix(0.6f, 1.0f, r.sightNow[i * 2]), r.sightNow[i * 2 + 1]);
            mini[i * 4] = byte(c.r);
            mini[i * 4 + 1] = byte(c.g);
            mini[i * 4 + 2] = byte(c.b);
            mini[i * 4 + 3] = 255;
        }
    for (const sim::Entity& e : w.entities()) {
        if (!sim::isMobile(e.type)) continue;
        const sim::Tile t = sim::tileOf(e.pos);
        if (!reveal && e.owner != player && !w.visible(player, t)) continue;
        const vec3 c = e.owner ? tribeColor(e.owner) * 1.5f : vec3(0.85f, 0.75f, 0.55f);
        const size_t i = static_cast<size_t>(Map::idx(t)) * 4;
        mini[i] = byte(c.r);
        mini[i + 1] = byte(c.g);
        mini[i + 2] = byte(c.b);
    }
    r.gpu.upload(r.sight, sight.data(), 4);
    r.gpu.upload(r.paint, paint.data(), 4);
    r.gpu.upload(r.minimap, mini.data(), 4);
}

namespace {
struct Batch {          // where the copies and the particles of one list lie in the buffers
    std::array<uint32_t, static_cast<size_t>(M::Count)> first{}, shown{}, casting{};       // of each shape first those in the picture, then those of which only the shadow may be
    uint32_t bits = 0;
};
}  // namespace

void Renderer::draw(const DrawList& list, engine::Ui& ui, glm::uvec2 size, const std::string& png, std::span<const Sitting> sittings) {
    Impl& r = *impl_;
    if (list.stage) r.setStage(*list.stage);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(r.gpu.device());
    if (!cmd) fail("command buffer");

    // --- upload
    const bool staged = list.stage != nullptr;
    std::vector<Instance> all, outside;
    std::vector<Particle> bits;
    auto pack = [&](const DrawList& l) {
        Batch b;
        const Sight eye(l.frame.viewProj), sun(l.frame.shadowProj);
        const glm::mat4 rows = glm::transpose(l.frame.viewProj);
        const bool lens = l.frame.lens.x > 0;
        auto away = [&](const Instance& i) { return glm::dot(rows[lens ? 3 : 2], vec4(i.row0.w, i.row1.w, i.row2.w, 1)); };
        for (size_t m = 0; m < l.meshes.size(); ++m) {
            b.first[m] = static_cast<uint32_t>(all.size());
            outside.clear();
            const vec4 mid(vec3(r.ball[m]), 1);
            for (const Instance& i : l.meshes[m]) {
                const vec3 at(glm::dot(i.row0, mid), glm::dot(i.row1, mid), glm::dot(i.row2, mid));
                const vec3 x(i.row0.x, i.row1.x, i.row2.x), y(i.row0.y, i.row1.y, i.row2.y), z(i.row0.z, i.row1.z, i.row2.z);
                const float radius = r.ball[m].w * std::sqrt(std::max({glm::dot(x, x), glm::dot(y, y), glm::dot(z, z)})) + 0.4f;    // and what the wind does to it
                if (eye.meets(at, radius)) all.push_back(i);
                else if (castsShadow(m) && sun.meets(at, radius)) outside.push_back(i);
            }
            b.shown[m] = static_cast<uint32_t>(all.size()) - b.first[m];
            std::sort(all.begin() + b.first[m], all.end(), [&](const Instance& p, const Instance& q) { return away(p) < away(q); });     // what hides others first, so that they need not be painted
            all.insert(all.end(), outside.begin(), outside.end());
            b.casting[m] = static_cast<uint32_t>(all.size()) - b.first[m];
        }
        b.bits = static_cast<uint32_t>(bits.size());
        bits.insert(bits.end(), l.decals.begin(), l.decals.end());
        bits.insert(bits.end(), l.particles.begin(), l.particles.end());
        return b;
    };
    const Batch valley = pack(list);
    std::vector<Batch> sat;
    for (const Sitting& one : sittings) sat.push_back(pack(one.picture));
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    r.instances.write(copy, all.data(), static_cast<uint32_t>(all.size() * sizeof(Instance)));
    r.particles.write(copy, bits.data(), static_cast<uint32_t>(bits.size() * sizeof(Particle)));
    r.uiVerts.write(copy, ui.vertices().data(), static_cast<uint32_t>(ui.vertices().size() * sizeof(UiVertex)));
    SDL_EndGPUCopyPass(copy);

    // --- where the picture goes. Only now: in a browser it is lost again when memory is mapped for an upload.
    SDL_GPUTexture* output = nullptr;
    if (r.gpu.window()) {
        Uint32 w = 0, h = 0;
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, r.gpu.window(), &output, &w, &h) || !output) {
            SDL_SubmitGPUCommandBuffer(cmd);  // minimised
            return;
        }
        size = {w, h};
    }
    r.resize(size);
    if (!output) output = r.final.handle;

    enum Which { Shadows, Crowns, Others };
    auto drawMeshes = [&](SDL_GPURenderPass* pass, const DrawList& l, const Batch& at, Which which) {
        const bool shadows = which == Shadows;
        const SDL_GPUBufferBinding b[] = {{r.meshVerts, 0}, {r.instances.handle(), 0}};
        SDL_BindGPUVertexBuffers(pass, 0, b, 2);
        for (size_t m = 0; m < l.meshes.size(); ++m) {
            const uint32_t n = shadows ? at.casting[m] : at.shown[m];
            const engine::MeshRange range = r.models.range[shadows ? shadowOf(m) : m];
            if (n && range.count && (shadows ? castsShadow(m) : isCrown(m) == (which == Crowns))) SDL_DrawGPUPrimitives(pass, range.count, n, range.first, at.first[m]);
        }
    };

    auto tell = [&](const Person& p, bool colours) {        // the shaders whom they are about to draw
        SDL_PushGPUVertexUniformData(cmd, 1, p.bone, offsetof(Person, dye));
        if (!colours) return;
        struct { vec4 dye[static_cast<size_t>(Stuff::Count)], look, origin, params, face; } paint;
        std::copy(std::begin(p.dye), std::end(p.dye), paint.dye);
        paint.look = p.look, paint.origin = p.origin, paint.params = p.params, paint.face = p.face;
        SDL_PushGPUFragmentUniformData(cmd, 1, &paint, sizeof paint);
    };
    auto drawPeople = [&](SDL_GPURenderPass* pass, const DrawList& l, bool shadows, bool beasts = true) {
        if (l.people.empty()) return;
        const SDL_GPUBufferBinding v{r.figureVerts, 0}, i{r.figureIndices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &v, 1);
        SDL_BindGPUIndexBuffer(pass, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        for (const Person& p : l.people) {
            if (!beasts && p.wears >> static_cast<size_t>(Wear::Deer)) continue;
            tell(p, !shadows);
            for (size_t w = 0; w < static_cast<size_t>(Wear::Count); ++w) {
                const engine::MeshRange range = r.models.figures.levels[shadows ? std::min<size_t>(p.level, 1) : p.level].range[w];
                if (p.wears >> w & 1 && range.count) SDL_DrawGPUIndexedPrimitives(pass, range.count, 1, range.first, 0, 0);
            }
        }
    };

    auto drawFuzz = [&](SDL_GPURenderPass* pass, const SDL_GPUTextureSamplerBinding* tex, const DrawList& l) {
        if (l.people.empty()) return;
        const SDL_GPUBufferBinding v{r.fuzzVerts, 0};
        SDL_BindGPUGraphicsPipeline(pass, r.fuzz);
        SDL_BindGPUVertexBuffers(pass, 0, &v, 1);
        SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
        const float share = fuzzShare(l.frame.right.w);
        for (const Person& p : l.people) {
            tell(p, true);
            for (size_t w = 0; w < static_cast<size_t>(Wear::Count); ++w) {
                const engine::MeshRange range = r.models.figures.coat[w];
                if (p.wears >> w & 1 && range.count) SDL_DrawGPUPrimitives(pass, 6, std::max(1u, static_cast<uint32_t>(static_cast<float>(range.count) * share)), 0, range.first);
            }
        }
    };

    auto castShadows = [&](const DrawList& l, const Batch& at, bool land) {
        SDL_GPUDepthStencilTargetInfo d{};
        d.texture = r.shadowMap.handle;
        d.clear_depth = 1;
        d.load_op = SDL_GPU_LOADOP_CLEAR;
        d.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, nullptr, 0, &d);
        if (land) {
            SDL_BindGPUGraphicsPipeline(pass, r.groundShadow);
            r.drawGround(pass, Sight(l.frame.shadowProj));
        }
        SDL_BindGPUGraphicsPipeline(pass, r.shadow);
        drawMeshes(pass, l, at, Shadows);
        SDL_BindGPUGraphicsPipeline(pass, r.personShadow);
        drawPeople(pass, l, true);
        SDL_EndGPURenderPass(pass);
    };
    auto drawBits = [&](SDL_GPURenderPass* pass, const SDL_GPUTextureSamplerBinding* tex, SDL_GPUGraphicsPipeline* how, uint32_t from, size_t many) {
        if (!many) return;
        const SDL_GPUBufferBinding b{r.particles.handle(), 0};
        SDL_BindGPUGraphicsPipeline(pass, how);
        SDL_BindGPUVertexBuffers(pass, 0, &b, 1);
        SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
        SDL_DrawGPUPrimitives(pass, 6, static_cast<Uint32>(many), 0, from);
    };
    auto drawFigures = [&](SDL_GPURenderPass* pass, const SDL_GPUTextureSamplerBinding* tex, const DrawList& l) {
        for (SDL_GPUGraphicsPipeline* p : {r.person, r.personOutline}) {
            SDL_BindGPUGraphicsPipeline(pass, p);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
            drawPeople(pass, l, false);
        }
        drawFuzz(pass, tex, l);
    };
    auto use = [&](const FrameUniforms& f) {
        SDL_PushGPUVertexUniformData(cmd, 0, &f, sizeof f);
        SDL_PushGPUFragmentUniformData(cmd, 0, &f, sizeof f);
    };

    // --- portraits, each finished before the valley needs the shadow map
    if (glm::ivec2 most(0); !sittings.empty()) {
        for (const Sitting& one : sittings) most = glm::max(most, one.size);
        r.seat(glm::max(glm::uvec2(most), glm::uvec2(engine::Ui::kFace)));
    }
    for (size_t i = 0; i < sittings.size(); ++i) {
        const Sitting& one = sittings[i];
        use(one.picture.frame);
        castShadows(one.picture, sat[i], one.dug);
        const bool ms = r.samples != SDL_GPU_SAMPLECOUNT_1;
        SDL_GPUColorTargetInfo c{};
        c.texture = ms ? r.sitterMs.handle : r.sitter.handle;
        c.load_op = SDL_GPU_LOADOP_CLEAR;
        c.store_op = ms ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
        c.resolve_texture = ms ? r.sitter.handle : nullptr;
        SDL_GPUDepthStencilTargetInfo d{};
        d.texture = r.sitterDepth.handle;
        d.clear_depth = 1;
        d.load_op = SDL_GPU_LOADOP_CLEAR;
        d.store_op = SDL_GPU_STOREOP_DONT_CARE;
        const vec2 wide(one.size);
        const SDL_GPUTextureSamplerBinding tex[] = {{r.shadowMap.handle, r.compare}, {r.sight.handle, r.linear}, {ui.glyphs().handle, r.linear}, {r.paint.handle, r.linear}};
        {
            SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &c, 1, &d);
            const SDL_GPUViewport view{0, 0, wide.x, wide.y, 0, 1};
            const SDL_Rect cut{0, 0, one.size.x, one.size.y};
            SDL_SetGPUViewport(pass, &view);
            SDL_SetGPUScissor(pass, &cut);
            SDL_PushGPUFragmentUniformData(cmd, 1, &one.canvas, sizeof one.canvas);
            SDL_BindGPUGraphicsPipeline(pass, r.canvas);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            if (one.dug) {
                SDL_BindGPUGraphicsPipeline(pass, r.ground);
                SDL_BindGPUFragmentSamplers(pass, 0, tex, 4);
                r.drawGround(pass, Sight(one.picture.frame.viewProj));
            }
            drawBits(pass, tex, r.decal, sat[i].bits, one.picture.decals.size());
            SDL_BindGPUGraphicsPipeline(pass, r.mesh);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
            drawMeshes(pass, one.picture, sat[i], Crowns);
            drawMeshes(pass, one.picture, sat[i], Others);
            drawFigures(pass, tex, one.picture);
            drawBits(pass, tex, r.particle, sat[i].bits + static_cast<uint32_t>(one.picture.decals.size()), one.picture.particles.size());
            SDL_EndGPURenderPass(pass);
        }
        {
            c = {};
            c.texture = r.likeness.handle;
            c.load_op = r.blank ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
            c.store_op = SDL_GPU_STOREOP_STORE;
            r.blank = false;
            SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &c, 1, nullptr);
            const glm::ivec2 at = one.cell < 0 ? glm::ivec2(0) : glm::ivec2(engine::Ui::kSheet + one.cell % engine::Ui::kFaces * engine::Ui::kFace, one.cell / engine::Ui::kFaces * engine::Ui::kFace);
            const SDL_GPUViewport view{static_cast<float>(at.x), static_cast<float>(at.y), wide.x, wide.y, 0, 1};
            const SDL_Rect cut{at.x, at.y, one.size.x, one.size.y};
            SDL_SetGPUViewport(pass, &view);
            SDL_SetGPUScissor(pass, &cut);
            const vec2 whole(r.sitter.w, r.sitter.h);
            const vec4 part(wide / whole, 1.0f / whole);
            SDL_PushGPUFragmentUniformData(cmd, 1, &part, sizeof part);
            const SDL_GPUTextureSamplerBinding from{r.sitter.handle, r.linear};
            SDL_BindGPUGraphicsPipeline(pass, r.portrait);
            SDL_BindGPUFragmentSamplers(pass, 0, &from, 1);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            SDL_EndGPURenderPass(pass);
        }
    }
    use(list.frame);
    castShadows(list, valley, !staged);

    // --- the world
    {
        SDL_GPUColorTargetInfo c{};
        const bool ms = r.samples != SDL_GPU_SAMPLECOUNT_1;
        c.texture = ms ? r.colorMs.handle : r.scene.handle;
        c.load_op = SDL_GPU_LOADOP_DONT_CARE;
        c.store_op = ms ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
        c.resolve_texture = ms ? r.scene.handle : nullptr;
        SDL_GPUDepthStencilTargetInfo d{};
        d.texture = r.depth.handle;
        d.clear_depth = 1;
        d.load_op = SDL_GPU_LOADOP_CLEAR;
        d.store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &c, 1, &d);
        SDL_GPUTextureSamplerBinding tex[4] = {
            {r.shadowMap.handle, r.compare}, {r.sight.handle, r.linear}, {ui.glyphs().handle, r.linear}, {r.paint.handle, r.linear}};

        // First the farthest, which has no depth; then the crowns of the trees, so that what they hide need not be painted; then the
        // ground and what lies on it like paint, and at last what stands there.
        if (staged) {
            SDL_PushGPUFragmentUniformData(cmd, 1, &list.sky, sizeof list.sky);
            SDL_BindGPUGraphicsPipeline(pass, r.sky);
        } else {
            const glm::vec3 right(list.frame.right), up(list.frame.up);
            // Centre of the picture on the plane, recovered from the view matrix.
            const glm::vec4 probe = glm::inverse(list.frame.viewProj) * glm::vec4(0, 0, 0.5f, 1);
            const glm::vec4 center(glm::dot(glm::vec3(probe), right), glm::dot(glm::vec3(probe), up), 0, 0);
            SDL_PushGPUFragmentUniformData(cmd, 1, &center, sizeof center);
            SDL_BindGPUGraphicsPipeline(pass, r.backdrop);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
        }
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);

        SDL_BindGPUGraphicsPipeline(pass, r.mesh);
        SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
        drawMeshes(pass, list, valley, Crowns);

        SDL_GPUBufferBinding b{};
        if (staged) {
            tex[3].texture = r.stagePaint.handle;
            b = {r.stageVerts, 0};
            const SDL_GPUBufferBinding i{r.stageIndices, 0};
            SDL_BindGPUGraphicsPipeline(pass, r.stage);
            SDL_BindGPUVertexBuffers(pass, 0, &b, 1);
            SDL_BindGPUIndexBuffer(pass, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 4);
            SDL_DrawGPUIndexedPrimitives(pass, r.stageCount, 1, 0, 0, 0);
        } else {
            SDL_BindGPUGraphicsPipeline(pass, r.ground);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 4);
            r.drawGround(pass, Sight(list.frame.viewProj));
        }

        drawBits(pass, tex, r.decal, valley.bits, list.decals.size());
        SDL_BindGPUGraphicsPipeline(pass, r.mesh);
        SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
        drawMeshes(pass, list, valley, Others);
        if (!staged) {          // before they are drawn themselves, or an arm would show through its own chest
            SDL_BindGPUGraphicsPipeline(pass, r.personBehind);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 3);
            drawPeople(pass, list, false, false);
        }
        drawFigures(pass, tex, list);
        if (!staged) {
            tex[3] = {r.heights.handle, r.linear};
            SDL_BindGPUGraphicsPipeline(pass, r.water);
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 4);
            SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
        }
        drawBits(pass, tex, r.particle, valley.bits + static_cast<uint32_t>(list.decals.size()), list.particles.size());
        SDL_EndGPURenderPass(pass);
    }

    // --- glow, grading, interface
    auto fullscreen = [&](SDL_GPUGraphicsPipeline* p, SDL_GPUTexture* to, std::initializer_list<const Texture*> from, auto&& then) {
        SDL_GPUColorTargetInfo c{};
        c.texture = to;
        c.load_op = SDL_GPU_LOADOP_DONT_CARE;
        c.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &c, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, p);
        SDL_GPUTextureSamplerBinding tex[4];
        Uint32 n = 0;
        for (const Texture* t : from) tex[n++] = {t->handle, r.linear};
        SDL_BindGPUFragmentSamplers(pass, 0, tex, n);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        then(pass);
        SDL_EndGPURenderPass(pass);
    };
    const auto nothing = [](SDL_GPURenderPass*) {};
    const vec2 texel(1.0f / static_cast<float>(r.bloomA.w), 1.0f / static_cast<float>(r.bloomA.h));
    vec4 step(texel.x, 0, 0.9f, 0);
    SDL_PushGPUFragmentUniformData(cmd, 0, &step, sizeof step);
    fullscreen(r.blur, r.bloomA.handle, {&r.scene}, nothing);
    step = {0, texel.y, 0, 0};
    SDL_PushGPUFragmentUniformData(cmd, 0, &step, sizeof step);
    fullscreen(r.blur, r.bloomB.handle, {&r.bloomA}, nothing);
    step = {1.0f / static_cast<float>(r.wideA.w), 0, 0, 0};
    SDL_PushGPUFragmentUniformData(cmd, 0, &step, sizeof step);
    fullscreen(r.blur, r.wideA.handle, {&r.bloomB}, nothing);
    step = {0, 1.0f / static_cast<float>(r.wideA.h), 0, 0};
    SDL_PushGPUFragmentUniformData(cmd, 0, &step, sizeof step);
    fullscreen(r.blur, r.wideB.handle, {&r.wideA}, nothing);
    SDL_PushGPUFragmentUniformData(cmd, 0, &list.frame, sizeof list.frame);
    {   // the air of the valley: mist, shafts of light, the glow round a fire
        SDL_GPUColorTargetInfo c{};
        c.texture = r.haze.handle;
        c.load_op = SDL_GPU_LOADOP_DONT_CARE;
        c.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &c, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, r.air);
        const SDL_GPUTextureSamplerBinding tex[] = {{r.shadowMap.handle, r.compare}, {r.sight.handle, r.linear}, {ui.glyphs().handle, r.linear}, {r.scene.handle, r.linear}};
        SDL_BindGPUFragmentSamplers(pass, 0, tex, 4);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
    }
    fullscreen(r.post, output, {&r.scene, &r.bloomB, &r.haze, &r.wideB}, [&](SDL_GPURenderPass* pass) {
        if (ui.vertices().empty()) return;
        const vec4 screen(size.x, size.y, ui.scale(), list.frame.sunDir.w);
        SDL_PushGPUVertexUniformData(cmd, 0, &screen, sizeof screen);
        SDL_BindGPUGraphicsPipeline(pass, r.ui);
        const SDL_GPUBufferBinding b{r.uiVerts.handle(), 0};
        SDL_BindGPUVertexBuffers(pass, 0, &b, 1);
        const SDL_GPUTextureSamplerBinding tex[] = {{ui.atlas().handle, r.linear}, {ui.glyphs().handle, r.linear}, {r.minimap.handle, r.linear}, {r.likeness.handle, r.linear}};
        SDL_BindGPUFragmentSamplers(pass, 0, tex, 4);
        SDL_DrawGPUPrimitives(pass, static_cast<Uint32>(ui.vertices().size()), 1, 0, 0);
    });
    if (!SDL_SubmitGPUCommandBuffer(cmd)) fail("frame");
    if (!png.empty() && !r.gpu.window()) {
        const auto pixels = r.gpu.readback(r.final);
        if (!engine::savePng(png, size.x, size.y, pixels.data())) SDL_Log("could not write %s", png.c_str());
    }
}

}  // namespace game
