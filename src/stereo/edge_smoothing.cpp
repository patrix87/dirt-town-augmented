// edge_smoothing.cpp - SMAA on the graphics card: two tables, two samplers, a pipeline for each of the three passes
// and one that shows what the first two found, and the textures the passes draw into, made once for a size of picture.
#include "stereo/edge_smoothing.h"
#include <cstring>
#include <functional>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/edge_smoothing_shaders.h"
// SMAA's two tables as its authors give them, areaTexBytes and searchTexBytes, which the build downloads with
// SMAA.hlsl (CMakeLists.txt): github.com/iryoku/smaa, MIT licence.
#include <AreaTex.h>
#include <SearchTex.h>

namespace dtvr::stereo {
namespace {

constexpr SDL_GPUTextureFormat kEdgesFormat = SDL_GPU_TEXTUREFORMAT_R8G8_UNORM;        // to the left, and above
constexpr SDL_GPUTextureFormat kWeightsFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;  // one for each side
constexpr Uint32 kCorners = 3;                                                         // of the one triangle

SDL_GPUTextureCreateInfo flatTexture(SDL_GPUTextureFormat format, Uint32 width, Uint32 height,
                                     SDL_GPUTextureUsageFlags usage) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return info;
}

}  // namespace

void EdgeSmoothing::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void EdgeSmoothing::stop() {
    if (device_ == nullptr) {
        return;
    }
    releaseTextures();
    releasePipelines();
    for (SDL_GPUTexture *&table : {std::ref(areaTable_), std::ref(searchTable_)}) {
        if (table != nullptr) {
            sdl_.SDL_ReleaseGPUTexture(device_, table);
            table = nullptr;
        }
    }
    for (SDL_GPUSampler *&sampler : {std::ref(mixing_), std::ref(single_)}) {
        if (sampler != nullptr) {
            sdl_.SDL_ReleaseGPUSampler(device_, sampler);
            sampler = nullptr;
        }
    }
    device_ = nullptr;
}

// SDL keeps each until the commands that use it are done.
void EdgeSmoothing::releaseTextures() {
    for (SDL_GPUTexture *&texture :
         {std::ref(edges_), std::ref(weights_), std::ref(smoothed_[0]), std::ref(smoothed_[1])}) {
        if (texture != nullptr) {
            sdl_.SDL_ReleaseGPUTexture(device_, texture);
            texture = nullptr;
        }
    }
}

void EdgeSmoothing::releasePipelines() {
    for (SDL_GPUGraphicsPipeline *&pipeline : {std::ref(edgesPipeline_), std::ref(weightsPipeline_),
                                               std::ref(blendPipeline_), std::ref(edgesViewPipeline_)}) {
        if (pipeline != nullptr) {
            sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, pipeline);
            pipeline = nullptr;
        }
    }
}

// Logged once; the game goes on and the eyes are shown as the game drew them. What was made stays until stop(): a
// picture smoothed earlier in this frame is still on its way to the headset.
void EdgeSmoothing::turnOff(const char *why) {
    log::info("stereo: the edges are not smoothed: {}: {}", why, sdl_.SDL_GetError());
    off_ = true;
}

SDL_GPUTexture *EdgeSmoothing::smooth(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, std::size_t eye,
                                      bool showEdges) {
    if (!works() || commands == nullptr || picture == nullptr) {
        return nullptr;
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(picture);
    if ((info.usage & SDL_GPU_TEXTUREUSAGE_SAMPLER) == 0 || !prepare(info)) {
        return nullptr;
    }
    SDL_GPUTexture *const into = smoothed_.at(eye);
    const std::array<SDL_GPUTextureSamplerBinding, 1> forEdges{{{.texture = picture, .sampler = single_}}};
    const std::array<SDL_GPUTextureSamplerBinding, 3> forWeights{{{.texture = edges_, .sampler = mixing_},
                                                                  {.texture = areaTable_, .sampler = mixing_},
                                                                  {.texture = searchTable_, .sampler = mixing_}}};
    const std::array<SDL_GPUTextureSamplerBinding, 2> forBlend{
        {{.texture = picture, .sampler = single_}, {.texture = weights_, .sampler = single_}}};
    const std::array<SDL_GPUTextureSamplerBinding, 3> forEdgesView{{{.texture = picture, .sampler = single_},
                                                                    {.texture = edges_, .sampler = single_},
                                                                    {.texture = weights_, .sampler = single_}}};
    // Three passes either way: the view of the edges takes the place of the blend.
    SDL_GPUGraphicsPipeline *const edgesView = showEdges ? edgesViewPipeline() : nullptr;
    const bool found = draw(commands, {.into = edges_, .pipeline = edgesPipeline_, .cleared = true}, forEdges) &&
                       draw(commands, {.into = weights_, .pipeline = weightsPipeline_, .cleared = false}, forWeights);
    const bool drawn =
        found &&
        (edgesView != nullptr ? draw(commands, {.into = into, .pipeline = edgesView, .cleared = false}, forEdgesView)
                              : draw(commands, {.into = into, .pipeline = blendPipeline_, .cleared = false}, forBlend));
    return drawn ? into : nullptr;
}

bool EdgeSmoothing::draw(SDL_GPUCommandBuffer *commands, const Pass &pass,
                         std::span<const SDL_GPUTextureSamplerBinding> textures) {
    SDL_GPUColorTargetInfo target{};
    target.texture = pass.into;
    target.load_op = pass.cleared ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;  // else every pixel is drawn
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const render = sdl_.SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    if (render == nullptr) {
        turnOff("no pass for it");
        return false;
    }
    sdl_.SDL_BindGPUGraphicsPipeline(render, pass.pipeline);
    sdl_.SDL_BindGPUFragmentSamplers(render, 0, textures.data(), static_cast<Uint32>(textures.size()));
    sdl_.SDL_DrawGPUPrimitives(render, kCorners, 1, 0, 0);
    sdl_.SDL_EndGPURenderPass(render);
    return true;
}

// What is there is kept: all of it is made at the first picture, the pipelines again for another format of picture,
// the textures again for another size.
bool EdgeSmoothing::prepare(const SDL_GPUTextureCreateInfo &picture) {
    if (!createSamplers() || !createTables()) {
        return false;
    }
    if ((blendPipeline_ == nullptr || blendFormat_ != picture.format) && !createPipelines(picture.format)) {
        return false;
    }
    const bool fits = smoothed_[0] != nullptr && smoothedInfo_.format == picture.format &&
                      smoothedInfo_.width == picture.width && smoothedInfo_.height == picture.height;
    return fits || createTextures(picture);
}

bool EdgeSmoothing::createSamplers() {
    if (mixing_ != nullptr && single_ != nullptr) {
        return true;
    }
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = SDL_GPU_FILTER_LINEAR;
    info.mag_filter = SDL_GPU_FILTER_LINEAR;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    mixing_ = sdl_.SDL_CreateGPUSampler(device_, &info);
    info.min_filter = SDL_GPU_FILTER_NEAREST;
    info.mag_filter = SDL_GPU_FILTER_NEAREST;
    single_ = sdl_.SDL_CreateGPUSampler(device_, &info);
    if (mixing_ == nullptr || single_ == nullptr) {
        turnOff("no samplers for it");
        return false;
    }
    return true;
}

bool EdgeSmoothing::createTables() {
    if (areaTable_ != nullptr && searchTable_ != nullptr) {
        return true;
    }
    const SDL_GPUTextureCreateInfo area =
        flatTexture(SDL_GPU_TEXTUREFORMAT_R8G8_UNORM, AREATEX_WIDTH, AREATEX_HEIGHT, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    const SDL_GPUTextureCreateInfo search =
        flatTexture(SDL_GPU_TEXTUREFORMAT_R8_UNORM, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    areaTable_ = sdl_.SDL_CreateGPUTexture(device_, &area);
    searchTable_ = sdl_.SDL_CreateGPUTexture(device_, &search);
    if (areaTable_ == nullptr || searchTable_ == nullptr ||
        !upload(areaTable_, areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT) ||
        !upload(searchTable_, searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT)) {
        turnOff("no tables for it");
        return false;
    }
    return true;
}

// Once, in commands of the mod's own, which reach the graphics card before the game's.
bool EdgeSmoothing::upload(SDL_GPUTexture *table, std::span<const unsigned char> bytes, Uint32 width, Uint32 height) {
    const auto size = static_cast<Uint32>(bytes.size());
    const SDL_GPUTransferBufferCreateInfo transferInfo{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size, .props = 0};
    SDL_GPUTransferBuffer *const transfer = sdl_.SDL_CreateGPUTransferBuffer(device_, &transferInfo);
    void *const memory = transfer != nullptr ? sdl_.SDL_MapGPUTransferBuffer(device_, transfer, false) : nullptr;
    SDL_GPUCommandBuffer *const commands = memory != nullptr ? sdl_.SDL_AcquireGPUCommandBuffer(device_) : nullptr;
    if (memory != nullptr) {
        std::memcpy(memory, bytes.data(), size);
        sdl_.SDL_UnmapGPUTransferBuffer(device_, transfer);
    }
    bool sent = false;
    if (commands != nullptr) {
        SDL_GPUCopyPass *const pass = sdl_.SDL_BeginGPUCopyPass(commands);
        const SDL_GPUTextureTransferInfo from{
            .transfer_buffer = transfer, .offset = 0, .pixels_per_row = width, .rows_per_layer = height};
        const SDL_GPUTextureRegion into{
            .texture = table, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0, .w = width, .h = height, .d = 1};
        sdl_.SDL_UploadToGPUTexture(pass, &from, &into, false);
        sdl_.SDL_EndGPUCopyPass(pass);
        sent = sdl_.SDL_SubmitGPUCommandBuffer(commands);
    }
    if (transfer != nullptr) {
        sdl_.SDL_ReleaseGPUTransferBuffer(device_, transfer);
    }
    return sent;
}

// The pipeline that shows the edges, made when it is first asked for: only a player with the debug setting does.
// nullptr, told once in the log, when it cannot be made: the picture is then smoothed as always.
SDL_GPUGraphicsPipeline *EdgeSmoothing::edgesViewPipeline() {
    if (edgesViewPipeline_ == nullptr && !noEdgesView_) {
        SDL_GPUShader *const vertexShader = createVertexShader();
        if (vertexShader != nullptr) {
            edgesViewPipeline_ =
                createPipeline(vertexShader, smoothingEdgesViewShader(), "edgesViewMain", 3, blendFormat_);
            sdl_.SDL_ReleaseGPUShader(device_, vertexShader);  // the pipeline keeps it
        }
        noEdgesView_ = edgesViewPipeline_ == nullptr;
        if (noEdgesView_) {
            log::info("stereo: the edges SMAA finds are not shown: no pipeline for it: {}", sdl_.SDL_GetError());
        }
    }
    return edgesViewPipeline_;
}

SDL_GPUShader *EdgeSmoothing::createVertexShader() {
    const std::span<const std::uint8_t> code = smoothingVertexShader();
    const SDL_GPUShaderCreateInfo info{.code_size = code.size(),
                                       .code = code.data(),
                                       .entrypoint = "vertexMain",
                                       .format = SDL_GPU_SHADERFORMAT_DXIL,
                                       .stage = SDL_GPU_SHADERSTAGE_VERTEX,
                                       .num_samplers = 0,
                                       .num_storage_textures = 0,
                                       .num_storage_buffers = 0,
                                       .num_uniform_buffers = 0,
                                       .props = 0};
    return sdl_.SDL_CreateGPUShader(device_, &info);
}

bool EdgeSmoothing::createPipelines(SDL_GPUTextureFormat picture) {
    releasePipelines();
    if ((sdl_.SDL_GetGPUShaderFormats(device_) & SDL_GPU_SHADERFORMAT_DXIL) == 0) {
        turnOff("the game's graphics device takes no DXIL shaders");
        return false;
    }
    SDL_GPUShader *const vertexShader = createVertexShader();
    if (vertexShader != nullptr) {
        edgesPipeline_ = createPipeline(vertexShader, smoothingEdgesShader(), "edgesMain", 1, kEdgesFormat);
        weightsPipeline_ = createPipeline(vertexShader, smoothingWeightsShader(), "weightsMain", 3, kWeightsFormat);
        blendPipeline_ = createPipeline(vertexShader, smoothingBlendShader(), "blendMain", 2, picture);
        sdl_.SDL_ReleaseGPUShader(device_, vertexShader);  // the pipelines keep it
    }
    blendFormat_ = picture;
    if (edgesPipeline_ == nullptr || weightsPipeline_ == nullptr || blendPipeline_ == nullptr) {
        turnOff("no shaders or pipelines for it");
        return false;
    }
    return true;
}

// One triangle over a picture of this format, drawn by this pixel shader, which reads so many textures.
SDL_GPUGraphicsPipeline *EdgeSmoothing::createPipeline(SDL_GPUShader *vertexShader, std::span<const std::uint8_t> code,
                                                       const char *entry, Uint32 textures,
                                                       SDL_GPUTextureFormat format) {
    const SDL_GPUShaderCreateInfo shader{.code_size = code.size(),
                                         .code = code.data(),
                                         .entrypoint = entry,
                                         .format = SDL_GPU_SHADERFORMAT_DXIL,
                                         .stage = SDL_GPU_SHADERSTAGE_FRAGMENT,
                                         .num_samplers = textures,
                                         .num_storage_textures = 0,
                                         .num_storage_buffers = 0,
                                         .num_uniform_buffers = 0,
                                         .props = 0};
    SDL_GPUShader *const pixelShader = sdl_.SDL_CreateGPUShader(device_, &shader);
    if (pixelShader == nullptr) {
        return nullptr;
    }
    SDL_GPUColorTargetDescription colour{};
    colour.format = format;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = &colour;
    info.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline *const pipeline = sdl_.SDL_CreateGPUGraphicsPipeline(device_, &info);
    sdl_.SDL_ReleaseGPUShader(device_, pixelShader);
    return pipeline;
}

// The edges, the weights and a smoothed picture for each eye, of the size of the eyes' picture.
bool EdgeSmoothing::createTextures(const SDL_GPUTextureCreateInfo &picture) {
    // Drawn into, then read by the next pass; SDL then leaves each in the state the headset's copy expects.
    constexpr SDL_GPUTextureUsageFlags kUsage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    releaseTextures();
    const SDL_GPUTextureCreateInfo edges = flatTexture(kEdgesFormat, picture.width, picture.height, kUsage);
    const SDL_GPUTextureCreateInfo weights = flatTexture(kWeightsFormat, picture.width, picture.height, kUsage);
    smoothedInfo_ = flatTexture(picture.format, picture.width, picture.height, kUsage);
    edges_ = sdl_.SDL_CreateGPUTexture(device_, &edges);
    weights_ = sdl_.SDL_CreateGPUTexture(device_, &weights);
    for (SDL_GPUTexture *&texture : smoothed_) {
        texture = sdl_.SDL_CreateGPUTexture(device_, &smoothedInfo_);
    }
    if (edges_ == nullptr || weights_ == nullptr || smoothed_[0] == nullptr || smoothed_[1] == nullptr) {
        turnOff("no textures for it");
        return false;
    }
    log::info("stereo: the edges of each eye's {} x {} pixels are smoothed with SMAA", picture.width, picture.height);
    return true;
}

}  // namespace dtvr::stereo
