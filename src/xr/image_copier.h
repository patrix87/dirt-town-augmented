// image_copier.h - copying whole images on the game's Direct3D 12 queue, after the work already on it.
#pragma once
#include <cstddef>
#include <span>
#include <optional>
#include "common/graphics_parts.h"
#include "xr/graphics_marks.h"
#include "xr/openxr_d3d12.h"
#include "xr/queue_commands.h"

namespace dtvr::xr {

struct ImageCopy {
    ID3D12Resource *from = nullptr;    // in the ALL_SHADER_RESOURCE state, before and after
    ID3D12Resource *into = nullptr;    // in the RENDER_TARGET state, before and after
    std::optional<GraphicsMark> then;  // a mark of time after this copy, with the debug setting
};

class ImageCopier {
  public:
    static constexpr std::size_t kMostImages = 5;  // in one call of copy: two eyes and three panels

    HRESULT start(ID3D12Device *device, ID3D12CommandQueue *queue) {
        return commands_.start(device, queue);
    }

    // Keeps the images copied from until the graphics card is done with them: their owner may release them at once.
    // marks: where the copies' marks of time go, and one before the first copy.
    HRESULT copy(std::span<const ImageCopy> copies, GraphicsMarks &marks);

    // Until the graphics card has made every copy.
    void wait() const {
        commands_.wait();
    }

  private:
    QueueCommands commands_;
};

}  // namespace dtvr::xr
