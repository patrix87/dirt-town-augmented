// outline_tags.cpp - the game's pixel shaders by what they draw.
#include "stereo/outline_tags.h"
#include <algorithm>
#include <array>

namespace dtvr::stereo {
namespace {

// The machines: part_vs draws them from the game's part rows; their paint and glass are the meshes that read the
// paint areas a machine has ("[model.paint]" in the game's modding manual).
constexpr std::array<std::string_view, 6> kMachines{"part_fs",
                                                    "part_fade_fs",
                                                    "mesh_paint_fs",
                                                    "mesh_paint_fade_fs",
                                                    "mesh_glass_paint_fs",
                                                    "mesh_glass_paint_over_fs"};

// The ground and nature: the terrain and its sheets, the soil's clods and grains, the trees and their logs, the rocks,
// the grass and the water.
constexpr std::array<std::string_view, 16> kNature{"terrain_fs",
                                                   "terrain_fs_sheet",
                                                   "terrain_culvert_fs",
                                                   "sheet_fs",
                                                   "clod_fs",
                                                   "grain_fs",
                                                   "tree_fs",
                                                   "tree_fade_fs",
                                                   "log_fs",
                                                   "rock_fs",
                                                   "grass_fs",
                                                   "grass_tuft_fs",
                                                   "water_fs",
                                                   "water_flow_fs",
                                                   "water_patch_fs",
                                                   "water_patch_culvert_fs"};

}  // namespace

OutlineTag outlineTagOf(std::string_view entry) {
    if (std::ranges::find(kMachines, entry) != kMachines.end()) {
        return OutlineTag::machine;
    }
    if (std::ranges::find(kNature, entry) != kNature.end()) {
        return OutlineTag::nature;
    }
    return OutlineTag::none;
}

bool tags(OutlineTag tag, const Settings &settings) {
    switch (tag) {
        case OutlineTag::machine:
            return settings.outlineMachines != settings.outlineInk;
        case OutlineTag::nature:
            return settings.outlineNature != settings.outlineInk;
        case OutlineTag::none:
            return false;
    }
    return false;
}

}  // namespace dtvr::stereo
