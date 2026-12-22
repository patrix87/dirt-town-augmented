// taa.cpp - the compute pipeline of taa.hlsl: its constants in the root signature, its five images through a heap
// that names them anew for each list, and one sampler that mixes the last result's pixels.
#include "stereo/taa.h"
#include <array>
#include <span>
#include "stereo/taa_shaders.h"
#include "xr/queue_commands.h"

namespace dtvr::stereo {
namespace {

constexpr UINT kConstantNumbers = 47;  // of 4 bytes, in the shader's cbuffer
static_assert(sizeof(TaaConstants) == kConstantNumbers * sizeof(float), "as the shader's cbuffer");

constexpr DXGI_FORMAT kDepthFormat = DXGI_FORMAT_R32_FLOAT;  // how a 32-bit depth image is read
constexpr UINT kGroup = 8;                                   // pixels, each way: the shader's thread group

// The images of one eye in one list, in the heap: four to read, as the shader's registers t0 to t3, and the one to
// write.
constexpr UINT kPictureAt = 0;
constexpr UINT kDepthAt = 1;
constexpr UINT kLastDepthAt = 2;
constexpr UINT kLastAt = 3;
constexpr UINT kSmoothedAt = 4;
constexpr UINT kRead = 4;
constexpr UINT kImages = 5;
constexpr UINT kEyes = 2;
// Lists whose images the heap names apart: one more than xr::QueueCommands lets be on their way to the graphics
// card at once, which is three, so no list's names are written over while it may still run.
constexpr UINT kLists = 4;

// The parameters of the root signature.
constexpr UINT kConstantsParameter = 0;
constexpr UINT kImagesParameter = 1;

// The same bytes read as they are: an sRGB format would have the graphics card change the values.
DXGI_FORMAT plainOf(DXGI_FORMAT format) {
    switch (format) {
        case DXGI_FORMAT_R8G8B8A8_UNORM:
        case DXGI_FORMAT_R8G8B8A8_TYPELESS:
            return DXGI_FORMAT_R8G8B8A8_UNORM;
        case DXGI_FORMAT_B8G8R8A8_UNORM:
        case DXGI_FORMAT_B8G8R8A8_TYPELESS:
            return DXGI_FORMAT_B8G8R8A8_UNORM;
        default:
            return DXGI_FORMAT_UNKNOWN;
    }
}

HRESULT createSignature(ID3D12Device *device, Microsoft::WRL::ComPtr<ID3D12RootSignature> &signature) {
    const std::array<D3D12_DESCRIPTOR_RANGE, 2> ranges{{{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
                                                         .NumDescriptors = kRead,
                                                         .BaseShaderRegister = 0,
                                                         .RegisterSpace = 0,
                                                         .OffsetInDescriptorsFromTableStart = kPictureAt},
                                                        {.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV,
                                                         .NumDescriptors = 1,
                                                         .BaseShaderRegister = 0,
                                                         .RegisterSpace = 0,
                                                         .OffsetInDescriptorsFromTableStart = kSmoothedAt}}};
    std::array<D3D12_ROOT_PARAMETER, 2> parameters{};
    parameters[kConstantsParameter].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[kConstantsParameter].Constants = {
        .ShaderRegister = 0, .RegisterSpace = 0, .Num32BitValues = kConstantNumbers};
    parameters[kImagesParameter].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[kImagesParameter].DescriptorTable = {.NumDescriptorRanges = static_cast<UINT>(ranges.size()),
                                                    .pDescriptorRanges = ranges.data()};
    // Mixes the four pixels around a place, and takes the picture's last pixel beyond its edge.
    const D3D12_STATIC_SAMPLER_DESC sampler{.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT,
                                            .AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                                            .AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                                            .AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                                            .MipLODBias = 0.0f,
                                            .MaxAnisotropy = 1,
                                            .ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
                                            .BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK,
                                            .MinLOD = 0.0f,
                                            .MaxLOD = D3D12_FLOAT32_MAX,
                                            .ShaderRegister = 0,
                                            .RegisterSpace = 0,
                                            .ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL};
    D3D12_ROOT_SIGNATURE_DESC description{};
    description.NumParameters = static_cast<UINT>(parameters.size());
    description.pParameters = parameters.data();
    description.NumStaticSamplers = 1;
    description.pStaticSamplers = &sampler;
    Microsoft::WRL::ComPtr<ID3DBlob> blob;
    HRESULT result = D3D12SerializeRootSignature(&description, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr);
    if (SUCCEEDED(result)) {
        result =
            device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&signature));
    }
    return result;
}

D3D12_SHADER_RESOURCE_VIEW_DESC readAs(DXGI_FORMAT format) {
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format = format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Texture2D.MipLevels = 1;
    return view;
}

}  // namespace

bool Taa::takes(DXGI_FORMAT format) {
    return plainOf(format) != DXGI_FORMAT_UNKNOWN;
}

HRESULT Taa::start(ID3D12Device *device) {
    device_ = device;
    HRESULT result = createSignature(device, signature_);
    if (SUCCEEDED(result)) {
        const std::span<const std::uint8_t> code = taaShader();
        D3D12_COMPUTE_PIPELINE_STATE_DESC description{};
        description.pRootSignature = signature_.Get();
        description.CS = {.pShaderBytecode = code.data(), .BytecodeLength = code.size()};
        result = device->CreateComputePipelineState(&description, IID_PPV_ARGS(&pipeline_));
    }
    if (SUCCEEDED(result)) {
        const D3D12_DESCRIPTOR_HEAP_DESC description{.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
                                                     .NumDescriptors = kLists * kEyes * kImages,
                                                     .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
                                                     .NodeMask = 0};
        result = device->CreateDescriptorHeap(&description, IID_PPV_ARGS(&heap_));
    }
    descriptorSize_ = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    return result;
}

void Taa::record(ID3D12GraphicsCommandList *list, std::uint64_t frame, std::size_t eye, const TaaPicture &picture,
                 const TaaConstants &constants) const {
    // Where this list names this eye's images.
    const UINT first = (static_cast<UINT>(frame % kLists) * kEyes + static_cast<UINT>(eye)) * kImages;
    const auto place = [this, first](UINT image) {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = heap_->GetCPUDescriptorHandleForHeapStart();
        handle.ptr += static_cast<SIZE_T>(first + image) * descriptorSize_;
        return handle;
    };
    const DXGI_FORMAT colours = plainOf(picture.picture->GetDesc().Format);
    const D3D12_SHADER_RESOURCE_VIEW_DESC colour = readAs(colours);
    const D3D12_SHADER_RESOURCE_VIEW_DESC depth = readAs(kDepthFormat);
    device_->CreateShaderResourceView(picture.picture, &colour, place(kPictureAt));
    device_->CreateShaderResourceView(picture.depth, &depth, place(kDepthAt));
    device_->CreateShaderResourceView(picture.lastDepth, &depth, place(kLastDepthAt));
    device_->CreateShaderResourceView(picture.last, &colour, place(kLastAt));
    D3D12_UNORDERED_ACCESS_VIEW_DESC written{};
    written.Format = colours;
    written.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    device_->CreateUnorderedAccessView(picture.smoothed, nullptr, &written, place(kSmoothedAt));

    const D3D12_RESOURCE_BARRIER toWrite = xr::transition(picture.smoothed, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,
                                                          D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    const D3D12_RESOURCE_BARRIER toRead = xr::transition(picture.smoothed, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                                                         D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    ID3D12DescriptorHeap *const heap = heap_.Get();
    D3D12_GPU_DESCRIPTOR_HANDLE images = heap->GetGPUDescriptorHandleForHeapStart();
    images.ptr += static_cast<UINT64>(first) * descriptorSize_;
    list->ResourceBarrier(1, &toWrite);
    list->SetDescriptorHeaps(1, &heap);
    list->SetComputeRootSignature(signature_.Get());
    list->SetPipelineState(pipeline_.Get());
    list->SetComputeRoot32BitConstants(kConstantsParameter, kConstantNumbers, &constants, 0);
    list->SetComputeRootDescriptorTable(kImagesParameter, images);
    list->Dispatch((picture.width + kGroup - 1) / kGroup, (picture.height + kGroup - 1) / kGroup, 1);
    list->ResourceBarrier(1, &toRead);
}

void Taa::stop() {
    heap_.Reset();
    pipeline_.Reset();
    signature_.Reset();
    device_.Reset();
}

}  // namespace dtvr::stereo
