// image_copier.h - copying whole images into the headset's, after the work already on the game's Direct3D 12 queue.
// On that queue when it is the session's too. When the session has a queue of the mod's own, in two steps: on the
// game's queue into images of the mod's own, three for each picture in turn, and from those on the session's queue,
// which waits on the graphics card for the first step. So the game's queue never waits for anything the VR software
// put on the session's, and the game may draw into its pictures again at once.
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <wrl/client.h>
#include "common/graphics_parts.h"
#include "xr/graphics_marks.h"
#include "xr/openxr_d3d12.h"
#include "xr/queue_commands.h"

namespace dtvr::xr {

struct ImageCopy {
    ID3D12Resource *from = nullptr;    // in the ALL_SHADER_RESOURCE state, before and after
    ID3D12Resource *into = nullptr;    // in the RENDER_TARGET state, before and after
    std::optional<GraphicsMark> then;  // a mark of time after this copy, with the debug setting
    std::size_t place = 0;             // of the picture, below kMostImages: the same from frame to frame
};

class ImageCopier {
  public:
    static constexpr std::size_t kMostImages = 8;  // in one call of copy: two eyes and six panels

    // queue: the game's. session: the queue the headset's session was created with, nullptr when that is the game's.
    HRESULT start(ID3D12Device *device, ID3D12CommandQueue *queue, ID3D12CommandQueue *session);

    // Keeps the images copied from until the graphics card is done with them: their owner may release them at once.
    // marks: where the copies' marks of time go, and one before the first copy: on the game's queue, so with a queue
    // of the session's own they tell the first step only.
    HRESULT copy(std::span<const ImageCopy> copies, GraphicsMarks &marks);

    // Until the graphics card has made every copy.
    void wait() const {
        commands_.wait();
        shown_.wait();
    }

  private:
    using Images = std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, kMostImages>;

    HRESULT copyAcross(std::span<const ImageCopy> copies, GraphicsMarks &marks);
    ID3D12Resource *between(Images &images, const ImageCopy &copy, HRESULT &result);

    QueueCommands commands_;  // on the game's queue
    QueueCommands shown_;     // on the session's own queue; not started without one
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    // With a queue of the session's own: the images between the two steps, in the COMMON state between two lists.
    // Those of a place are read by the list recorded in that place of shown_, and written again after it has run.
    std::array<Images, QueueCommands::kAhead> between_;
    bool across_ = false;
};

}  // namespace dtvr::xr
