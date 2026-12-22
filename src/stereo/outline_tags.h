// outline_tags.h - which of the game's draws are machines and which the ground and nature, by the pixel shader they are
// drawn with, so that the player can have no black ink on either. Pure code, no graphics calls.
#pragma once
#include <cstdint>
#include <string_view>
#include "common/settings.h"

namespace dtvr::stereo {

enum class OutlineTag : std::uint8_t {
    none,     // everything else: buildings, poles, the figures, the sky, the grade sticks' own drawing
    machine,  // the machines' parts, their paint and their glass
    nature,   // the ground, the soil, the trees, the rocks, the grass and the water
};

// By the entry point of the pixel shader the game makes a pipeline with, as it names it (shaders/*.dxil, build
// 27535554). What each draws is a guess from its name and its inputs, to be checked in the game.
OutlineTag outlineTagOf(std::string_view entry);

// Whether the player wants no black ink on things of this tag.
bool quiets(OutlineTag tag, const Settings &settings);

// What a quieted draw's normals are scaled by: the blend constant of the eyes' scene passes. outline.hlsl makes them
// whole again with kQuietScale, 64.
constexpr float kQuietScale = 1.0f / 64.0f;

// The game's pictures in its scene passes: its colour first, then its normals with the depth.
constexpr std::uint32_t kNormalsTarget = 1;

}  // namespace dtvr::stereo
