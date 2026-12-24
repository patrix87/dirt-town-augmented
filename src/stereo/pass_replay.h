// pass_replay.h - both eyes from one run of the game's renderer (Eye Drawing: One Run): each pass of the eye's picture
// recorded as the game makes it (src/stereo/pass_recorder.h), and played again for the other eye right after it ends,
// in the same command buffer, into the other eye's copies of the game's images (src/stereo/eye_twins.h), with the other
// eye's constants; what both eyes share (the shadow maps, the probes, the mirrors) drawn once. Anything in the run that
// cannot be played again so (a copy, a blit, mipmaps or a compute pass on an image of the eye, a pass shared by both
// eyes that reads one) breaks the run: the frame is then drawn as Same Camera, and the log says why, once for each
// reason.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include "mod/sdl_table.h"
#include "stereo/eye_passes.h"
#include "stereo/eye_twins.h"
#include "stereo/pass_recorder.h"

namespace dtvr::stereo {

// What playing a pass again needs of the other eye: its shader constants, and what the mod puts into an eye's pass as
// it begins (the lenses' hidden area, the machines' blend constant).
class OtherEye {
  public:
    // The constants the game gave, for the other eye: valid until the next call.
    virtual std::span<const std::byte> constants(std::span<const std::byte> given, bool forPixels) = 0;
    virtual void passBegun(SDL_GPURenderPass *pass, std::span<const SDL_GPUColorTargetInfo> targets,
                           const SDL_GPUDepthStencilTargetInfo *depth) = 0;

    OtherEye(const OtherEye &) = delete;
    OtherEye &operator=(const OtherEye &) = delete;
    OtherEye(OtherEye &&) = delete;
    OtherEye &operator=(OtherEye &&) = delete;

  protected:
    OtherEye() = default;
    ~OtherEye() = default;
};

class PassReplay {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // A run for both eyes begins, in these commands. scene: the eye's picture's size as drawn; finalImage: the game's
    // image the eye's picture is expected in, whose twin is finalTwin, the mod's texture for the other eye (either
    // nullptr: none known yet).
    void runStarts(ImageSize scene, const SDL_GPUTexture *finalImage, SDL_GPUTexture *finalTwin);
    void runEnds();

    // Whether a run is played now: the hooks then tell it the game's calls.
    bool running() const {
        return running_;
    }

    // Whether something in the run could not be played again, and what.
    bool broken() const {
        return !why_.empty();
    }

    std::string_view why() const {
        return why_;
    }

    // The other eye's copy of a game's image, when the run made one.
    SDL_GPUTexture *twinOf(const SDL_GPUTexture *source) const {
        return twins_.existing(source);
    }

    // The game releases a texture. Any thread.
    void textureReleased(const SDL_GPUTexture *texture) {
        twins_.released(texture);
    }

    // The other eye's copies of the game's images are released: One Run is no longer chosen.
    void releaseTwins() {
        twins_.stop();
    }

    // The mod releases one of its own textures, which may stand in for a twin.
    void forget(const SDL_GPUTexture *texture) {
        twins_.forget(texture);
    }

    // The game's calls in a run, through the mod's hooks.
    void passBegun(SDL_GPUCommandBuffer *commands, std::span<const SDL_GPUColorTargetInfo> targets,
                   const SDL_GPUDepthStencilTargetInfo *depth);
    void passEnded(OtherEye &eye);
    void pipeline(SDL_GPUGraphicsPipeline *pipeline);
    void viewport(const SDL_GPUViewport &viewport);
    void scissor(const SDL_Rect &scissor);
    void blendConstants(SDL_FColor constants);
    void stencilReference(Uint8 reference);
    void vertexBuffers(Uint32 first, std::span<const SDL_GPUBufferBinding> bindings);
    void indexBuffer(const SDL_GPUBufferBinding &binding, SDL_GPUIndexElementSize size);

    enum class Stage : std::uint8_t {
        vertex,
        fragment,
        compute
    };

    void samplers(Stage stage, Uint32 first, std::span<const SDL_GPUTextureSamplerBinding> bindings);
    void storageTextures(Stage stage, Uint32 first, std::span<SDL_GPUTexture *const> textures);
    void storageBuffers(Stage stage, Uint32 first, std::span<SDL_GPUBuffer *const> buffers);
    void draw(Uint32 vertices, Uint32 instances, Uint32 firstVertex, Uint32 firstInstance);
    void drawIndexed(Uint32 indices, Uint32 instances, Uint32 firstIndex, Sint32 vertexOffset, Uint32 firstInstance);
    void drawIndirect(SDL_GPUBuffer *buffer, Uint32 offset, Uint32 count, bool indexed);

    // The game gave a stage constants: given as it gave them, sent as SDL got them for the eye drawn.
    void pushed(Stage stage, Uint32 slot, std::span<const std::byte> given, std::span<const std::byte> sent);

    // The operations outside passes that touch the game's images.
    void computeBegun(std::span<const SDL_GPUStorageTextureReadWriteBinding> written);
    void copied(const SDL_GPUTexture *from, const SDL_GPUTexture *into);
    void blitted(const SDL_GPUTexture *from, const SDL_GPUTexture *into);
    void mipmapped(const SDL_GPUTexture *texture);

    // For the log: the passes played again in the last run, the twins and their bytes.
    std::size_t replayed() const {
        return replayed_;
    }

    std::size_t twins() const {
        return twins_.count();
    }

    std::uint64_t twinBytes() const {
        return twins_.bytes();
    }

  private:
    enum class Why : std::uint8_t;

    void breakRun(Why why);
    bool isEyeImage(const SDL_GPUTexture *texture) const;
    void readOutside(const SDL_GPUTexture *texture);
    template <class Item>
    void recordList(std::uint16_t code, Uint32 first, std::span<const Item> items);
    bool beginTwinPass(OtherEye &eye);
    void play(const RecordedCall &call, OtherEye &eye);
    void playList(std::uint16_t code, std::span<const std::byte> bytes);
    void restore();

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;  // the real SDL's: what is played again is not the game's call, so no hook of the mod's sees it
    EyeTwins twins_;
    PassRecorder recorder_;
    SDL_GPUCommandBuffer *commands_ = nullptr;
    SDL_GPURenderPass *pass_ = nullptr;  // the other eye's, while it is played
    ImageSize scene_;
    std::string_view why_;
    std::uint32_t whyLogged_ = 0;  // a bit for each reason the log gave
    std::size_t replayed_ = 0;
    bool running_ = false;
};

}  // namespace dtvr::stereo
