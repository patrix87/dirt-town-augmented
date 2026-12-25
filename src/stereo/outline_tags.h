// outline_tags.h - which of the game's draws are machines and which the ground and nature, by the pixel shader they are
// drawn with, so that the player can give the black ink on each a width of its own. Pure code, no graphics calls.
// Their pipelines are always tagged as the game makes them, whatever the widths, so that each slider covers its own
// type alone, also when the player changes them in play (product owner, 2026-12-23).
#pragma once
#include <cstdint>
#include <string_view>

namespace dtvr::stereo {

enum class OutlineTag : std::uint8_t {
    none,     // everything else: buildings, poles, the figures, the sky, the grade sticks' own drawing
    machine,  // the machines' parts, their paint and their glass
    nature,   // the ground, the soil, the trees, the rocks, the grass and the water
};

// By the entry point of the pixel shader the game makes a pipeline with, as it names it (shaders/*.dxil, build
// 27535554). What each draws is a guess from its name and its inputs, to be checked in the game.
OutlineTag outlineTagOf(std::string_view entry);

// How a tagged draw marks what it draws in the normals image, for outline.hlsl (kMachineScale there): a machine's
// normal 64 times as short, by the blend constant of the eyes' scene passes; the ground's and nature's depth negated,
// by its blend, which needs no constant. The lengths alone cannot tell two tags apart: anything under 0.3 long is a
// thing without a normal, and a machine's without one, scaled, falls where a third group's would be.
constexpr float kMachineScale = 1.0f / 64.0f;

// The game's pictures in its scene passes: its colour first, then its normals with the depth.
constexpr std::uint32_t kNormalsTarget = 1;

}  // namespace dtvr::stereo
