// motion_pass.cpp - the compute pipeline of motion_pass.hlsl: its constants in the root signature, the depth image
// and the image of motion through a heap of three descriptors.
#include "stereo/motion_pass.h"
#include <span>
#include "stereo/motion_pass_shaders.h"
#include "xr/queue_commands.h"

namespace dtvr::stereo {
namespace {

constexpr UINT kConstantNumbers = 37;  // of 4 bytes, in the shader's cbuffer: two matrices and five more
static_assert(sizeof(MotionConstants) == kConstantNumbers * sizeof(float), "as the shader's cbuffer");

constexpr DXGI_FORMAT kMotionFormat = DXGI_FORMAT_R16G16_FLOAT;
constexpr DXGI_FORMAT kDepthFormat = DXGI_FORMAT_R32_FLOAT;  // how a 32-bit depth image is read
constexpr UINT kGroup = 8;                                   // pixels, each way: the shader's thread group

// The places in the heap.
constexpr UINT kDepthAt = 0;  // and the other eye's after it
constexpr UINT kMotionAt = 2;
constexpr UINT kDescriptors = 3;

// The parameters of the root signature.
constexpr UINT kConstantsParameter = 0;
constexpr UINT kDepthParameter = 1;
constexpr UINT kMotionParameter = 2;

D3D12_ROOT_PARAMETER tableOf(const D3D12_DESCRIPTOR_RANGE &range) {
    D3D12_ROOT_PARAMETER parameter{};
    parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameter.DescriptorTable = {.NumDescriptorRanges = 1, .pDescriptorRanges = &range};
    parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    return parameter;
}

HRESULT createSignature(ID3D12Device *device, Microsoft::WRL::ComPtr<ID3D12RootSignature> &signature) {
    const D3D12_DESCRIPTOR_RANGE depth{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
                                       .NumDescriptors = 1,
                                       .BaseShaderRegister = 0,
                                       .RegisterSpace = 0,
                                       .OffsetInDescriptorsFromTableStart = 0};
    const D3D12_DESCRIPTOR_RANGE motion{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV,
                                        .NumDescriptors = 1,
                                        .BaseShaderRegister = 0,
                                        .RegisterSpace = 0,
                                        .OffsetInDescriptorsFromTableStart = 0};
    D3D12_ROOT_PARAMETER constants{};
    constants.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    constants.Constants = {.ShaderRegister = 0, .RegisterSpace = 0, .Num32BitValues = kConstantNumbers};
    constants.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    const std::array<D3D12_ROOT_PARAMETER, 3> parameters{constants, tableOf(depth), tableOf(motion)};
    D3D12_ROOT_SIGNATURE_DESC description{};
    description.NumParameters = static_cast<UINT>(parameters.size());
    description.pParameters = parameters.data();
    Microsoft::WRL::ComPtr<ID3DBlob> blob;
    HRESULT result = D3D12SerializeRootSignature(&description, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr);
    if (SUCCEEDED(result)) {
        result =
            device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&signature));
    }
    return result;
}

D3D12_CPU_DESCRIPTOR_HANDLE cpuAt(ID3D12DescriptorHeap *heap, UINT place, UINT size) {
    D3D12_CPU_DESCRIPTOR_HANDLE handle = heap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<SIZE_T>(place) * size;
    return handle;
}

D3D12_GPU_DESCRIPTOR_HANDLE gpuAt(ID3D12DescriptorHeap *heap, UINT place, UINT size) {
    D3D12_GPU_DESCRIPTOR_HANDLE handle = heap->GetGPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<UINT64>(place) * size;
    return handle;
}

}  // namespace

HRESULT MotionPass::start(ID3D12Device *device) {
    device_ = device;
    HRESULT result = createSignature(device, signature_);
    if (SUCCEEDED(result)) {
        const std::span<const std::uint8_t> code = motionShader();
        D3D12_COMPUTE_PIPELINE_STATE_DESC description{};
        description.pRootSignature = signature_.Get();
        description.CS = {.pShaderBytecode = code.data(), .BytecodeLength = code.size()};
        result = device->CreateComputePipelineState(&description, IID_PPV_ARGS(&pipeline_));
    }
    if (SUCCEEDED(result)) {
        const D3D12_DESCRIPTOR_HEAP_DESC description{.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
                                                     .NumDescriptors = kDescriptors,
                                                     .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
                                                     .NodeMask = 0};
        result = device->CreateDescriptorHeap(&description, IID_PPV_ARGS(&heap_));
    }
    descriptorSize_ = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    return result;
}

HRESULT MotionPass::fit(std::uint32_t width, std::uint32_t height, const std::array<ID3D12Resource *, 2> &depthImages) {
    if (!heap_) {
        return E_NOT_VALID_STATE;
    }
    if (!image_ || width != width_ || height != height_) {
        image_.Reset();
        const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_DEFAULT,
                                         .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                         .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
                                         .CreationNodeMask = 0,
                                         .VisibleNodeMask = 0};
        D3D12_RESOURCE_DESC description{};
        description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        description.Width = width;
        description.Height = height;
        description.DepthOrArraySize = 1;
        description.MipLevels = 1;
        description.Format = kMotionFormat;
        description.SampleDesc.Count = 1;
        description.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        const HRESULT result = device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description,
                                                                D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, nullptr,
                                                                IID_PPV_ARGS(&image_));
        if (FAILED(result)) {
            return result;
        }
        width_ = width;
        height_ = height;
    }
    for (UINT eye = 0; eye < depthImages.size(); eye++) {
        D3D12_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format = kDepthFormat;
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        view.Texture2D.MipLevels = 1;
        device_->CreateShaderResourceView(depthImages.at(eye), &view,
                                          cpuAt(heap_.Get(), kDepthAt + eye, descriptorSize_));
    }
    D3D12_UNORDERED_ACCESS_VIEW_DESC view{};
    view.Format = kMotionFormat;
    view.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    device_->CreateUnorderedAccessView(image_.Get(), nullptr, &view, cpuAt(heap_.Get(), kMotionAt, descriptorSize_));
    return S_OK;
}

void MotionPass::record(ID3D12GraphicsCommandList *list, std::size_t eye, const MotionConstants &constants) const {
    const D3D12_RESOURCE_BARRIER toWrite = xr::transition(image_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                                          D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    const D3D12_RESOURCE_BARRIER toRead = xr::transition(image_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                                                         D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    ID3D12DescriptorHeap *const heap = heap_.Get();
    list->ResourceBarrier(1, &toWrite);
    list->SetDescriptorHeaps(1, &heap);
    list->SetComputeRootSignature(signature_.Get());
    list->SetPipelineState(pipeline_.Get());
    list->SetComputeRoot32BitConstants(kConstantsParameter, kConstantNumbers, &constants, 0);
    list->SetComputeRootDescriptorTable(kDepthParameter,
                                        gpuAt(heap, kDepthAt + static_cast<UINT>(eye), descriptorSize_));
    list->SetComputeRootDescriptorTable(kMotionParameter, gpuAt(heap, kMotionAt, descriptorSize_));
    list->Dispatch((width_ + kGroup - 1) / kGroup, (height_ + kGroup - 1) / kGroup, 1);
    list->ResourceBarrier(1, &toRead);
}

void MotionPass::stop() {
    image_.Reset();
    heap_.Reset();
    pipeline_.Reset();
    signature_.Reset();
    device_.Reset();
    width_ = 0;
    height_ = 0;
}

}  // namespace dtvr::stereo
