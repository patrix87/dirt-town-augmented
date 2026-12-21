// hidden_area.cpp - the lenses' hidden area on the graphics card: a buffer with its corners, a pipeline of the mod's
// own for each kind of pass the game draws an eye's scene with, and one draw in each such pass.
#include "stereo/hidden_area.h"
#include <algorithm>
#include <cstring>
#include <utility>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/hidden_area_shaders.h"

namespace dtvr::stereo {
namespace {

// SDL's formats for depth images are in a row, from this one.
std::optional<std::size_t> depthFormatIndex(SDL_GPUTextureFormat format, std::size_t formats) {
    const int index = static_cast<int>(format) - static_cast<int>(SDL_GPU_TEXTUREFORMAT_D16_UNORM);
    return index >= 0 && static_cast<std::size_t>(index) < formats ? std::optional(static_cast<std::size_t>(index))
                                                                   : std::nullopt;
}

bool sameEdges(const EyeView &one, const EyeView &other) {
    return one.left == other.left && one.right == other.right && one.up == other.up && one.down == other.down;
}

}  // namespace

void HiddenArea::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void HiddenArea::stop() {
    if (device_ == nullptr) {
        return;
    }
    releaseBuffer();
    for (const Pipeline &made : pipelines_) {
        sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, made.pipeline);
    }
    pipelines_.clear();
    if (blackPipeline_ != nullptr) {
        sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, blackPipeline_);
        blackPipeline_ = nullptr;
    }
    if (blackShader_ != nullptr) {
        sdl_.SDL_ReleaseGPUShader(device_, blackShader_);
        blackShader_ = nullptr;
    }
    if (vertexShader_ != nullptr) {
        sdl_.SDL_ReleaseGPUShader(device_, vertexShader_);
        vertexShader_ = nullptr;
    }
    if (pixelShader_ != nullptr) {
        sdl_.SDL_ReleaseGPUShader(device_, pixelShader_);
        pixelShader_ = nullptr;
    }
    version_.reset();
    device_ = nullptr;
}

void HiddenArea::releaseBuffer() {
    if (buffer_ != nullptr) {
        sdl_.SDL_ReleaseGPUBuffer(device_, buffer_);  // SDL keeps it until the commands that use it are done
        buffer_ = nullptr;
    }
    ranges_ = {};
}

// Logged once; the game goes on and draws all of each picture, as without the mod's part in it.
void HiddenArea::turnOff(const char *why) {
    log::info("stereo: the lenses' hidden area is drawn in full: {}: {}", why, sdl_.SDL_GetError());
    off_ = true;
    releaseBuffer();
}

void HiddenArea::pipelineCreated(const SDL_GPUGraphicsPipelineCreateInfo &info) {
    const std::optional<std::size_t> format = depthFormatIndex(info.target_info.depth_stencil_format, kDepthFormats);
    if (!info.target_info.has_depth_stencil_target || !info.depth_stencil_state.enable_depth_test || !format) {
        return;
    }
    const SDL_GPUCompareOp test = info.depth_stencil_state.compare_op;
    if (test == SDL_GPU_COMPAREOP_GREATER || test == SDL_GPU_COMPAREOP_GREATER_OR_EQUAL) {
        greater_.at(*format)++;
    } else if (test == SDL_GPU_COMPAREOP_LESS || test == SDL_GPU_COMPAREOP_LESS_OR_EQUAL) {
        less_.at(*format)++;
    }
}

std::optional<DepthTests> HiddenArea::depthTests(SDL_GPUTextureFormat format) const {
    const std::optional<std::size_t> index = depthFormatIndex(format, kDepthFormats);
    return index ? std::optional(DepthTests{.greater = greater_.at(*index), .less = less_.at(*index)}) : std::nullopt;
}

void HiddenArea::update(const xr::Headset &headset, const xr::EyeViews &views) {
    drawn_ = {};
    if (off_ || device_ == nullptr) {
        return;
    }
    if (version_ == headset.hiddenAreaVersion() && sameEdges(views[0], views_[0]) && sameEdges(views[1], views_[1])) {
        return;
    }
    version_ = headset.hiddenAreaVersion();
    views_ = views;
    releaseBuffer();
    std::vector<MaskVertex> vertices;
    std::array<Range, 2> ranges{};
    for (std::size_t eye = 0; eye < ranges.size(); eye++) {
        const std::vector<MaskVertex> reversed = maskVertices(headset.hiddenArea(eye), views.at(eye), 1.0f);
        const std::vector<MaskVertex> forward = maskVertices(headset.hiddenArea(eye), views.at(eye), 0.0f);
        ranges.at(eye) = {.first = static_cast<Uint32>(vertices.size()), .count = static_cast<Uint32>(reversed.size())};
        vertices.insert(vertices.end(), reversed.begin(), reversed.end());
        vertices.insert(vertices.end(), forward.begin(), forward.end());
    }
    if (!vertices.empty() && upload(vertices)) {
        ranges_ = ranges;
    }
}

// Once for each change of the areas, in commands of the mod's own, which reach the graphics card before the game's.
bool HiddenArea::upload(std::span<const MaskVertex> vertices) {
    const auto size = static_cast<Uint32>(vertices.size_bytes());
    const SDL_GPUBufferCreateInfo bufferInfo{.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = size, .props = 0};
    const SDL_GPUTransferBufferCreateInfo transferInfo{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size, .props = 0};
    buffer_ = sdl_.SDL_CreateGPUBuffer(device_, &bufferInfo);
    SDL_GPUTransferBuffer *transfer = sdl_.SDL_CreateGPUTransferBuffer(device_, &transferInfo);
    void *memory = transfer != nullptr ? sdl_.SDL_MapGPUTransferBuffer(device_, transfer, false) : nullptr;
    SDL_GPUCommandBuffer *commands = memory != nullptr ? sdl_.SDL_AcquireGPUCommandBuffer(device_) : nullptr;
    bool sent = false;
    if (memory != nullptr) {
        std::memcpy(memory, vertices.data(), size);
        sdl_.SDL_UnmapGPUTransferBuffer(device_, transfer);
    }
    if (buffer_ != nullptr && commands != nullptr) {
        SDL_GPUCopyPass *pass = sdl_.SDL_BeginGPUCopyPass(commands);
        const SDL_GPUTransferBufferLocation from{.transfer_buffer = transfer, .offset = 0};
        const SDL_GPUBufferRegion into{.buffer = buffer_, .offset = 0, .size = size};
        sdl_.SDL_UploadToGPUBuffer(pass, &from, &into, false);
        sdl_.SDL_EndGPUCopyPass(pass);
    }
    if (commands != nullptr) {
        sent = sdl_.SDL_SubmitGPUCommandBuffer(commands) && buffer_ != nullptr;
    }
    if (!sent) {
        turnOff("no buffer for it");
    }
    if (transfer != nullptr) {
        sdl_.SDL_ReleaseGPUTransferBuffer(device_, transfer);
    }
    return sent;
}

void HiddenArea::draw(SDL_GPURenderPass *pass, std::size_t eye, std::span<const SDL_GPUColorTargetInfo> targets,
                      const SDL_GPUDepthStencilTargetInfo &depth) {
    const Range range = ranges_.at(eye);
    if (off_ || buffer_ == nullptr || range.count == 0 || depth.texture == nullptr ||
        depth.load_op != SDL_GPU_LOADOP_CLEAR || targets.size() > kMostTargets) {
        return;
    }
    const SDL_GPUTextureCreateInfo &image = textureInfo(depth.texture);
    const std::optional<std::size_t> format = depthFormatIndex(image.format, kDepthFormats);
    const std::optional<DepthTests> tests = depthTests(image.format);
    if (!format || !tests) {
        return;
    }
    const std::optional<float> nearest = nearestDepth(depth.clear_depth, *tests);
    report(*format, depth, *tests, nearest.has_value());
    if (!nearest) {
        return;
    }
    PassFormats formats{.depth = image.format, .samples = image.sample_count, .colours = {}, .colourCount = 0};
    for (const SDL_GPUColorTargetInfo &target : targets) {
        if (target.texture == nullptr) {
            return;
        }
        formats.colours.at(formats.colourCount++) = textureInfo(target.texture).format;
    }
    SDL_GPUGraphicsPipeline *pipeline = pipelineFor(formats);
    if (pipeline == nullptr) {
        return;
    }
    const SDL_GPUBufferBinding corners{.buffer = buffer_, .offset = 0};
    sdl_.SDL_BindGPUGraphicsPipeline(pass, pipeline);
    sdl_.SDL_BindGPUVertexBuffers(pass, 0, &corners, 1);
    sdl_.SDL_DrawGPUPrimitives(pass, range.count, 1, *nearest == 1.0f ? range.first : range.first + range.count, 0);
    drawn_.at(eye) = true;
}

void HiddenArea::blacken(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *image, std::size_t eye) {
    const Range range = ranges_.at(eye);
    if (off_ || !drawn_.at(eye) || buffer_ == nullptr || range.count == 0 || commands == nullptr || image == nullptr) {
        return;
    }
    SDL_GPUGraphicsPipeline *pipeline = blackPipelineFor(textureInfo(image).format);
    if (pipeline == nullptr) {
        return;
    }
    SDL_GPUColorTargetInfo target{};
    target.texture = image;
    target.load_op = SDL_GPU_LOADOP_LOAD;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *pass = sdl_.SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    if (pass == nullptr) {
        return;
    }
    const SDL_GPUBufferBinding corners{.buffer = buffer_, .offset = 0};
    sdl_.SDL_BindGPUGraphicsPipeline(pass, pipeline);
    sdl_.SDL_BindGPUVertexBuffers(pass, 0, &corners, 1);
    sdl_.SDL_DrawGPUPrimitives(pass, range.count, 1, range.first, 0);
    sdl_.SDL_EndGPURenderPass(pass);
}

// Once for each format of depth image: what the game does with depth, and what the mod makes of it.
void HiddenArea::report(std::size_t format, const SDL_GPUDepthStencilTargetInfo &depth, const DepthTests &tests,
                        bool drawn) {
    if (std::exchange(reported_.at(format), true)) {
        return;
    }
    log::info("stereo: the game clears the eyes' depth (format {}) to {}; of its pipelines for it, {} let the greater "
              "depth pass and {} the lesser: the lenses' hidden area is {}",
              static_cast<int>(textureInfo(depth.texture).format), depth.clear_depth, tests.greater, tests.less,
              !drawn                      ? "drawn in full, as the near end of the depth range is not clear"
              : depth.clear_depth == 0.0f ? "left out, at depth 1 (reversed depth)"
                                          : "left out, at depth 0");
}

bool HiddenArea::createShaders() {
    if (vertexShader_ != nullptr && pixelShader_ != nullptr) {
        return true;
    }
    if ((sdl_.SDL_GetGPUShaderFormats(device_) & SDL_GPU_SHADERFORMAT_DXIL) == 0) {
        turnOff("the game's graphics device takes no DXIL shaders");
        return false;
    }
    const auto create = [this](std::span<const std::uint8_t> code, const char *entry, SDL_GPUShaderStage stage) {
        const SDL_GPUShaderCreateInfo info{.code_size = code.size(),
                                           .code = code.data(),
                                           .entrypoint = entry,
                                           .format = SDL_GPU_SHADERFORMAT_DXIL,
                                           .stage = stage,
                                           .num_samplers = 0,
                                           .num_storage_textures = 0,
                                           .num_storage_buffers = 0,
                                           .num_uniform_buffers = 0,
                                           .props = 0};
        return sdl_.SDL_CreateGPUShader(device_, &info);
    };
    vertexShader_ = create(hiddenAreaVertexShader(), "vertexMain", SDL_GPU_SHADERSTAGE_VERTEX);
    pixelShader_ = create(hiddenAreaPixelShader(), "pixelMain", SDL_GPU_SHADERSTAGE_FRAGMENT);
    if (vertexShader_ == nullptr || pixelShader_ == nullptr) {
        turnOff("no shaders for it");
        return false;
    }
    return true;
}

// The game draws an eye's scene with a few kinds of passes; a pipeline is made the first time each is seen.
SDL_GPUGraphicsPipeline *HiddenArea::pipelineFor(const PassFormats &formats) {
    constexpr std::size_t kMostPipelines = 8;
    const auto made = std::ranges::find(pipelines_, formats, &Pipeline::formats);
    if (made != pipelines_.end()) {
        return made->pipeline;
    }
    if (pipelines_.size() >= kMostPipelines) {
        return nullptr;  // more kinds than expected: those passes are drawn in full
    }
    SDL_GPUGraphicsPipeline *pipeline = createShaders() ? createPipeline(formats) : nullptr;
    if (pipeline != nullptr) {
        pipelines_.push_back({.formats = formats, .pipeline = pipeline});
    }
    return pipeline;
}

// Black over the area in a picture of this format, with no depth image; made again when the format changes.
SDL_GPUGraphicsPipeline *HiddenArea::blackPipelineFor(SDL_GPUTextureFormat format) {
    if (blackPipeline_ != nullptr && blackFormat_ == format) {
        return blackPipeline_;
    }
    if (!createShaders()) {
        return nullptr;
    }
    if (blackShader_ == nullptr) {
        const std::span<const std::uint8_t> code = hiddenAreaBlackShader();
        const SDL_GPUShaderCreateInfo shader{.code_size = code.size(),
                                             .code = code.data(),
                                             .entrypoint = "blackMain",
                                             .format = SDL_GPU_SHADERFORMAT_DXIL,
                                             .stage = SDL_GPU_SHADERSTAGE_FRAGMENT,
                                             .num_samplers = 0,
                                             .num_storage_textures = 0,
                                             .num_storage_buffers = 0,
                                             .num_uniform_buffers = 0,
                                             .props = 0};
        blackShader_ = sdl_.SDL_CreateGPUShader(device_, &shader);
    }
    if (blackPipeline_ != nullptr) {
        sdl_.SDL_ReleaseGPUGraphicsPipeline(device_, blackPipeline_);
        blackPipeline_ = nullptr;
    }
    if (blackShader_ == nullptr) {
        return nullptr;
    }
    const SDL_GPUVertexBufferDescription buffer{
        .slot = 0, .pitch = sizeof(MaskVertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX, .instance_step_rate = 0};
    const SDL_GPUVertexAttribute corner{
        .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = 0};
    SDL_GPUColorTargetDescription colour{};
    colour.format = format;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader_;
    info.fragment_shader = blackShader_;
    info.vertex_input_state = {.vertex_buffer_descriptions = &buffer,
                               .num_vertex_buffers = 1,
                               .vertex_attributes = &corner,
                               .num_vertex_attributes = 1};
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = &colour;
    info.target_info.num_color_targets = 1;
    blackPipeline_ = sdl_.SDL_CreateGPUGraphicsPipeline(device_, &info);
    blackFormat_ = format;
    return blackPipeline_;
}

// Writes the depth everywhere in the area, whatever is there, and no colour.
SDL_GPUGraphicsPipeline *HiddenArea::createPipeline(const PassFormats &formats) {
    const SDL_GPUVertexBufferDescription buffer{
        .slot = 0, .pitch = sizeof(MaskVertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX, .instance_step_rate = 0};
    const SDL_GPUVertexAttribute corner{
        .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = 0};
    std::array<SDL_GPUColorTargetDescription, kMostTargets> colours{};
    for (std::size_t i = 0; i < formats.colourCount; i++) {
        colours.at(i).format = formats.colours.at(i);
        colours.at(i).blend_state.enable_color_write_mask = true;
        colours.at(i).blend_state.color_write_mask = 0;
    }
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader_;
    info.fragment_shader = pixelShader_;
    info.vertex_input_state = {.vertex_buffer_descriptions = &buffer,
                               .num_vertex_buffers = 1,
                               .vertex_attributes = &corner,
                               .num_vertex_attributes = 1};
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = formats.samples;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = true;
    info.target_info.color_target_descriptions = colours.data();
    info.target_info.num_color_targets = static_cast<Uint32>(formats.colourCount);
    info.target_info.depth_stencil_format = formats.depth;
    info.target_info.has_depth_stencil_target = true;
    SDL_GPUGraphicsPipeline *pipeline = sdl_.SDL_CreateGPUGraphicsPipeline(device_, &info);
    if (pipeline == nullptr) {
        turnOff("no pipeline for it");
    }
    return pipeline;
}

}  // namespace dtvr::stereo
