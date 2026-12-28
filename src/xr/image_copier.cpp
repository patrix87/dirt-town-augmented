// image_copier.cpp - each copy between two changes of the images' states, in one list of the mod's own.
#include "xr/image_copier.h"
#include <array>

namespace dtvr::xr {

static_assert(ImageCopier::kMostImages <= QueueCommands::kMostKept, "every image copied from is kept");

namespace {

// One copy between two changes of both images' states.
void recordCopy(ID3D12GraphicsCommandList *list, ID3D12Resource *from, D3D12_RESOURCE_STATES fromIs,
                ID3D12Resource *into, D3D12_RESOURCE_STATES intoIs) {
    const std::array before = {transition(from, fromIs, D3D12_RESOURCE_STATE_COPY_SOURCE),
                               transition(into, intoIs, D3D12_RESOURCE_STATE_COPY_DEST)};
    const std::array after = {transition(from, D3D12_RESOURCE_STATE_COPY_SOURCE, fromIs),
                              transition(into, D3D12_RESOURCE_STATE_COPY_DEST, intoIs)};
    list->ResourceBarrier(static_cast<UINT>(before.size()), before.data());
    list->CopyResource(into, from);
    list->ResourceBarrier(static_cast<UINT>(after.size()), after.data());
}

}  // namespace

HRESULT ImageCopier::start(ID3D12Device *device, ID3D12CommandQueue *queue, ID3D12CommandQueue *session) {
    device_ = device;
    across_ = session != nullptr;
    const HRESULT result = commands_.start(device, queue);
    return SUCCEEDED(result) && across_ ? shown_.start(device, session) : result;
}

HRESULT ImageCopier::copy(std::span<const ImageCopy> copies, GraphicsMarks &marks) {
    if (copies.size() > kMostImages) {
        return E_INVALIDARG;
    }
    if (across_) {
        return copyAcross(copies, marks);
    }
    HRESULT result = S_OK;
    ID3D12GraphicsCommandList *const list = commands_.begin(result);
    if (list == nullptr) {
        return result;
    }
    marks.mark(list, GraphicsMark::copyBegin);
    for (const ImageCopy &copy : copies) {
        commands_.keep(copy.from);
        recordCopy(list, copy.from, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, copy.into,
                   D3D12_RESOURCE_STATE_RENDER_TARGET);
        if (copy.then) {
            marks.mark(list, *copy.then);
        }
    }
    return commands_.submit();
}

// The image of the mod's own that this picture goes through: made the first time, and anew when the picture has
// another size or format. No list that the graphics card has yet to run uses the one it replaces (QueueCommands::
// place). nullptr with the error in `result` when there is none.
ID3D12Resource *ImageCopier::between(Images &images, const ImageCopy &copy, HRESULT &result) {
    if (copy.place >= images.size()) {
        result = E_INVALIDARG;
        return nullptr;
    }
    Microsoft::WRL::ComPtr<ID3D12Resource> &image = images.at(copy.place);
    D3D12_RESOURCE_DESC wanted = copy.from->GetDesc();
    wanted.Alignment = 0;
    wanted.Flags = D3D12_RESOURCE_FLAG_NONE;  // only copied into and from
    if (image) {
        const D3D12_RESOURCE_DESC has = image->GetDesc();
        if (has.Width == wanted.Width && has.Height == wanted.Height && has.Format == wanted.Format &&
            has.MipLevels == wanted.MipLevels && has.DepthOrArraySize == wanted.DepthOrArraySize) {
            return image.Get();
        }
        image.Reset();
    }
    const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_DEFAULT,
                                     .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                     .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
                                     .CreationNodeMask = 0,
                                     .VisibleNodeMask = 0};
    // COMMON between two lists: a state of its own on each queue, changed back in the same list, so that neither
    // queue counts on what the other left.
    result = device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &wanted, D3D12_RESOURCE_STATE_COMMON,
                                              nullptr, IID_PPV_ARGS(&image));
    return SUCCEEDED(result) ? image.Get() : nullptr;
}

// The session's queue first: its list in this place has run, so the images it read are free to be written again.
HRESULT ImageCopier::copyAcross(std::span<const ImageCopy> copies, GraphicsMarks &marks) {
    HRESULT result = S_OK;
    ID3D12GraphicsCommandList *const show = shown_.begin(result);
    if (show == nullptr) {
        return result;
    }
    Images &images = between_.at(shown_.place());
    ID3D12GraphicsCommandList *const list = commands_.begin(result);
    if (list == nullptr) {
        return result;
    }
    marks.mark(list, GraphicsMark::copyBegin);
    for (const ImageCopy &copy : copies) {
        ID3D12Resource *const image = between(images, copy, result);
        if (image == nullptr) {
            return result;
        }
        commands_.keep(copy.from);
        recordCopy(list, copy.from, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, image, D3D12_RESOURCE_STATE_COMMON);
        recordCopy(show, image, D3D12_RESOURCE_STATE_COMMON, copy.into, D3D12_RESOURCE_STATE_RENDER_TARGET);
        if (copy.then) {
            marks.mark(list, *copy.then);
        }
    }
    result = commands_.submit();
    return SUCCEEDED(result) ? shown_.submit(commands_.fence(), commands_.last()) : result;
}

}  // namespace dtvr::xr
