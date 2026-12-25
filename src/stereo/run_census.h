// run_census.h - with the debug setting, what the game does inside one run of its renderer: each pass with the size,
// format, load and cycle of its images and what it is to the eyes (src/stereo/eye_passes.h), the compute passes,
// copies, blits and mipmaps that touch an image of the eye, the shader constants by stage and slot, and how much of the
// run is spent in SDL's calls. Logged when a run's passes are not like any logged before, a few times a session: what
// drawing both eyes from one run needs to know of the real game, which only the product owner's sessions can tell. On
// the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <intrin.h>
#include <span>
#include <string_view>
#include "mod/sdl_table.h"
#include "stereo/eye_passes.h"

namespace dtvr::stereo {

class RunCensus {
  public:
    // Whether a run is counted now.
    bool counting() const {
        return counting_;
    }

    // A run of the renderer begins for a picture of this size (the scene's, as drawn).
    void runStarts(ImageSize scene);

    // It ended: logged when its passes are new. name: whose picture it was, for the log.
    void runEnds(std::string_view name);

    void passBegun(std::span<const SDL_GPUColorTargetInfo> targets, const SDL_GPUDepthStencilTargetInfo *depth);
    void passEnded();

    // The pass or the compute pass now reads these textures.
    void read(std::span<SDL_GPUTexture *const> textures);
    void read(std::span<const SDL_GPUTextureSamplerBinding> bindings);

    // A draw of the pass now.
    void drawn() {
        draws_++;
    }

    // written: the textures a compute pass writes.
    void computeBegun(std::span<const SDL_GPUStorageTextureReadWriteBinding> written);

    // from or into nullptr: an upload into a texture, or a download from one.
    void copied(const SDL_GPUTexture *from, const SDL_GPUTexture *into);
    void blitted(const SDL_GPUTexture *from, const SDL_GPUTexture *into);
    void mipmapped(const SDL_GPUTexture *texture);

    enum class Stage : std::uint8_t {
        vertex,
        fragment,
        compute
    };

    void pushed(Stage stage, Uint32 slot, Uint32 bytes);

    // So many ticks of the processor's counter in one of SDL's calls.
    void inSdl(std::uint64_t ticks);

    // The time of one of SDL's calls, for the census while it counts.
    class SdlTime {
      public:
        explicit SdlTime(RunCensus *census)
            : census_(census != nullptr && census->counting() ? census : nullptr),
              before_(census_ != nullptr ? __rdtsc() : 0) {}

        ~SdlTime() {
            if (census_ != nullptr) {
                census_->inSdl(__rdtsc() - before_);
            }
        }

        SdlTime(const SdlTime &) = delete;
        SdlTime &operator=(const SdlTime &) = delete;
        SdlTime(SdlTime &&) = delete;
        SdlTime &operator=(SdlTime &&) = delete;

      private:
        RunCensus *census_;
        std::uint64_t before_;
    };

  private:
    static constexpr std::size_t kMostTargets = 4;     // colour images of a pass, SDL's
    static constexpr std::size_t kMostPasses = 160;    // described in a run; more are counted
    static constexpr std::size_t kMostEyeImages = 64;  // drawn by the eye's passes in a run
    static constexpr std::size_t kMostOthers = 48;     // compute passes, copies, blits, mipmaps described
    static constexpr std::size_t kSlots = 4;           // uniform slots of a stage, SDL's
    static constexpr std::size_t kStages = 3;
    static constexpr std::size_t kMostLogged = 12;  // runs logged in a session
    static constexpr std::size_t kSignatures = 32;  // of runs seen, so as not to log them again

    struct Image {
        ImageSize size;
        int format = 0;
        SDL_GPULoadOp load = SDL_GPU_LOADOP_LOAD;
        bool cycled = false;
    };

    struct Pass {
        PassKind kind = PassKind::shared;
        std::array<Image, kMostTargets> colours{};
        std::uint32_t colourCount = 0;
        Image depth;
        bool hasDepth = false;
        std::uint32_t draws = 0;
        std::uint32_t eyeReads = 0;    // reads of images the eye's passes drew in this run
        std::uint32_t earlyReads = 0;  // of eye sized images not drawn yet in this run: kept from the last frame
        std::uint32_t pushes = 0;
    };

    enum class OtherKind : std::uint8_t {
        compute,
        copy,
        upload,
        download,
        blit,
        mipmaps
    };

    struct Other {
        OtherKind kind = OtherKind::copy;
        std::uint32_t afterPass = 0;  // how many passes came before it
        ImageSize from;
        ImageSize into;
        bool fromEye = false;  // an image the eye's passes drew in this run, or of the eye's size
        bool intoEye = false;
        std::uint32_t reads = 0;  // of the eye's images, in a compute pass
    };

    struct Slot {
        std::uint32_t inEyePasses = 0;
        std::uint32_t elsewhere = 0;
        std::uint32_t least = 0;  // bytes
        std::uint32_t most = 0;
    };

    bool isEyeImage(const SDL_GPUTexture *texture) const;
    bool touchesEye(const SDL_GPUTexture *texture) const;
    void noteEyeImage(const SDL_GPUTexture *texture);
    void addOther(OtherKind kind, const SDL_GPUTexture *from, const SDL_GPUTexture *into);
    std::uint64_t signature() const;
    bool isNew(std::uint64_t signature);
    void report(std::string_view name) const;
    void logPass(std::size_t index, const Pass &pass) const;
    void logOthers() const;
    void logSlots() const;

    bool counting_ = false;
    ImageSize scene_;
    std::array<Pass, kMostPasses> passes_{};
    std::size_t passCount_ = 0;  // also those not described
    bool inPass_ = false;
    std::uint32_t draws_ = 0;
    std::array<const SDL_GPUTexture *, kMostEyeImages> eyeImages_{};
    std::size_t eyeImageCount_ = 0;
    std::array<Other, kMostOthers> others_{};
    std::size_t otherCount_ = 0;
    std::array<std::array<Slot, kSlots>, kStages> slots_{};
    std::uint64_t startTicks_ = 0;
    std::int64_t startClock_ = 0;
    std::uint64_t sdlEyeTicks_ = 0;    // in SDL's calls in the eye's passes
    std::uint64_t sdlOtherTicks_ = 0;  // and in the rest of the run
    std::array<std::uint64_t, kSignatures> seen_{};
    std::size_t seenCount_ = 0;
    std::size_t logged_ = 0;
};

}  // namespace dtvr::stereo
