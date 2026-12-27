// picture_maker.h - telling the pictures the game makes of its modded machines from its scene.
// After an update of the game or of a mod, the game draws each modded machine once, with a renderer of its own, and
// keeps the picture for its menus. The mod has no part in those: they are not what the player looks at.
#pragma once
#include <array>
#include <cstddef>

namespace dtvr::stereo {

class PictureMaker {
  public:
    // Whether the game's function that makes the pictures called the renderer. from: the address the call returns to.
    // Each place of a call is looked at once, some microseconds; then a comparison or a few. On the render thread.
    bool calls(const void *from);

  private:
    struct Place {
        const void *from = nullptr;
        bool makesPictures = false;
    };

    static constexpr std::size_t kMostPlaces = 32;  // the game has 11 (build 27535554)
    std::array<Place, kMostPlaces> places_{};
    std::size_t count_ = 0;
};

}  // namespace dtvr::stereo
