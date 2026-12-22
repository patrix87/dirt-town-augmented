// image_copier.cpp - each copy between two changes of the images' states, in one list of the mod's own.
#include "xr/image_copier.h"
#include <array>

namespace dtvr::xr {

static_assert(ImageCopier::kMostImages <= QueueCommands::kMostKept, "every image copied from is kept");

HRESULT ImageCopier::copy(std::span<const ImageCopy> copies, GraphicsMarks &marks) {
    if (copies.size() > kMostImages) {
        return E_INVALIDARG;
    }
    HRESULT result = S_OK;
    ID3D12GraphicsCommandList *const list = commands_.begin(result);
    if (list == nullptr) {
        return result;
    }
    marks.mark(list, GraphicsMark::copyBegin);
    for (const ImageCopy &copy : copies) {
        commands_.keep(copy.from);
        const std::array before = {
            transition(copy.from, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE),
            transition(copy.into, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST)};
        const std::array after = {
            transition(copy.from, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE),
            transition(copy.into, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET)};
        list->ResourceBarrier(static_cast<UINT>(before.size()), before.data());
        list->CopyResource(copy.into, copy.from);
        list->ResourceBarrier(static_cast<UINT>(after.size()), after.data());
        if (copy.then) {
            marks.mark(list, *copy.then);
        }
    }
    return commands_.submit();
}

}  // namespace dtvr::xr
