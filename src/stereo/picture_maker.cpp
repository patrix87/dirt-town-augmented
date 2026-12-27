// picture_maker.cpp - knowing the game's function that makes the pictures of modded machines by what it logs.
#include "stereo/picture_maker.h"
#include <algorithm>
#include <span>
#include "mod/log.h"
#include "stereo/game_code.h"

namespace dtvr::stereo {

bool PictureMaker::calls(const void *from) {
    const std::span known = std::span(places_).first(count_);
    if (const auto place = std::ranges::find(known, from, &Place::from); place != known.end()) {
        return place->makesPictures;
    }
    if (count_ == places_.size()) {
        return false;
    }
    // "mod picture: '%s', box %.1f x %.1f x %.1f m seen from ...": three more of its texts begin so, and no other
    // function's do (build 27535554).
    const bool makesPictures = usesText(from, "mod picture: ");
    places_.at(count_) = {.from = from, .makesPictures = makesPictures};
    count_++;
    if (makesPictures) {
        log::info("stereo: the game makes pictures of its modded machines (from game offset {:#x}): they are drawn as "
                  "without the mod",
                  gameOffset(from));
    }
    return makesPictures;
}

}  // namespace dtvr::stereo
