// dlss.cpp - NGX: started on the game's device, asked whether DLSS can run, one DLSS feature for each eye, and each
// frame's evaluation recorded into a command list of the mod's own.
#include "stereo/dlss.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <nvsdk_ngx.h>
#include <nvsdk_ngx_helpers_d3d.h>
#include "mod/log.h"

namespace dtvr::stereo {
namespace {

// What NGX knows the mod by: any GUID of the mod's own, as it has no application ID from NVIDIA.
constexpr const char *kProjectId = "6f2c1d5e-8a47-4b39-9c1e-d0a7b35f2e84";
constexpr const char *kEngineVersion = "1.0";
constexpr UINT kNvidia = 0x10DE;  // PCI vendor ID

// Whether a result of NGX is a failure: the kind is in its upper bits (NVSDK_NGX_FAILED, without its comparison of
// a signed with an unsigned number).
bool failed(NVSDK_NGX_Result result) {
    constexpr unsigned int kKind = 0xFFF00000;
    return (static_cast<unsigned int>(result) & kKind) == static_cast<unsigned int>(NVSDK_NGX_Result_Fail);
}

// NGX's name of a result, for the log.
std::string nameOf(NVSDK_NGX_Result result) {
    const wchar_t *const wide = GetNGXResultAsString(result);
    std::string name;
    for (const wchar_t *at = wide; at != nullptr && *at != L'\0'; at++) {
        name += static_cast<char>(*at);  // NGX's names are ASCII
    }
    return std::format("{} (0x{:08x})", name, static_cast<unsigned int>(result));
}

// Whether the game draws on an NVIDIA graphics card: NGX is not started on another.
bool isNvidia(ID3D12Device *device) {
    Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    DXGI_ADAPTER_DESC1 description{};
    return SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
           SUCCEEDED(factory->EnumAdapterByLuid(device->GetAdapterLuid(), IID_PPV_ARGS(&adapter))) &&
           SUCCEEDED(adapter->GetDesc1(&description)) && description.VendorId == kNvidia;
}

// NGX's own log lines, which it only writes when the player has switched its logging on in Windows' registry
// (NVIDIA's ngx_log_on.reg): into the mod's log, and into no files of NGX's own. Any thread.
void NVSDK_CONV logLine(const char *message, NVSDK_NGX_Logging_Level /*level*/, NVSDK_NGX_Feature /*source*/) {
    std::string_view line = message != nullptr ? message : "";
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.remove_suffix(1);
    }
    log::info("ngx: {}", line);
}

NVSDK_NGX_PerfQuality_Value qualityOf(UpscaleMode mode) {
    switch (mode) {
        case UpscaleMode::quality:
        case UpscaleMode::ultra:  // its size is the mod's own, inside what Quality takes
            return NVSDK_NGX_PerfQuality_Value_MaxQuality;
        case UpscaleMode::balanced:
            return NVSDK_NGX_PerfQuality_Value_Balanced;
        case UpscaleMode::performance:
            return NVSDK_NGX_PerfQuality_Value_MaxPerf;
        case UpscaleMode::native:
            break;
    }
    return NVSDK_NGX_PerfQuality_Value_DLAA;
}

}  // namespace

bool Dlss::start(ID3D12Device *device, const std::filesystem::path &folder) {
    if (!isNvidia(device)) {
        log::write("dlss: not available: the game does not draw on an NVIDIA graphics card");
        return false;
    }
    std::error_code ignored;
    if (!std::filesystem::exists(folder / "nvngx_dlss.dll", ignored)) {
        log::info("dlss: not available: nvngx_dlss.dll is not in {}", folder.string());
        return false;
    }
    std::wstring path = folder.wstring();
    // NOLINTNEXTLINE(misc-const-correctness): NGX takes its list of paths as pointers to text it may change
    wchar_t *paths = path.data();
    NVSDK_NGX_FeatureCommonInfo info{};
    info.PathListInfo = {.Path = &paths, .Length = 1};
    info.LoggingInfo = {.LoggingCallback = logLine,
                        .MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_OFF,
                        .DisableOtherLoggingSinks = true};
    const NVSDK_NGX_Result result = NVSDK_NGX_D3D12_Init_with_ProjectID(
        kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, kEngineVersion, path.c_str(), device, &info, NVSDK_NGX_Version_API);
    if (failed(result)) {
        log::info("dlss: not available: NGX did not start: {}; the graphics card is no RTX one, or its driver is "
                  "too old",
                  nameOf(result));
        return false;
    }
    device_ = device;
    started_ = true;
    if (!isAvailable()) {
        stop();
        return false;
    }
    return true;
}

// What NGX tells of DLSS on this computer, and the parameters every call is given.
bool Dlss::isAvailable() {
    if (failed(NVSDK_NGX_D3D12_GetCapabilityParameters(&capabilities_))) {
        capabilities_ = nullptr;
        log::write("dlss: not available: the graphics driver is too old for this DLSS");
        return false;
    }
    int needsDriver = 0;
    unsigned int major = 0;
    unsigned int minor = 0;
    NVSDK_NGX_Parameter_GetI(capabilities_, NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &needsDriver);
    NVSDK_NGX_Parameter_GetUI(capabilities_, NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMajor, &major);
    NVSDK_NGX_Parameter_GetUI(capabilities_, NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMinor, &minor);
    if (needsDriver != 0) {
        log::info("dlss: not available: the graphics driver is too old, it needs version {}.{} or newer", major, minor);
        return false;
    }
    int available = 0;
    int allowed = 0;
    NVSDK_NGX_Parameter_GetI(capabilities_, NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    const NVSDK_NGX_Result asked =
        NVSDK_NGX_Parameter_GetI(capabilities_, NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &allowed);
    if (available == 0 || (!failed(asked) && failed(static_cast<NVSDK_NGX_Result>(allowed)))) {
        log::info("dlss: not available on this graphics card (an RTX one is needed), or not allowed: {}",
                  nameOf(static_cast<NVSDK_NGX_Result>(allowed)));
        return false;
    }
    const NVSDK_NGX_Result allocated = NVSDK_NGX_D3D12_AllocateParameters(&parameters_);
    if (failed(allocated)) {
        parameters_ = nullptr;
        log::info("dlss: not available: no parameters from NGX: {}", nameOf(allocated));
        return false;
    }
    return true;
}

// As NGX_DLSS_GET_OPTIMAL_SETTINGS of NGX's helpers does: the function NGX gives for it, asked with the size shown
// and the mode.
std::optional<PictureSize> Dlss::bestSize(UpscaleMode mode, const PictureSize &shown) const {
    void *callback = nullptr;
    if (capabilities_ == nullptr) {
        return std::nullopt;
    }
    NVSDK_NGX_Parameter_GetVoidPointer(capabilities_, NVSDK_NGX_Parameter_DLSSOptimalSettingsCallback, &callback);
    if (callback == nullptr) {
        return std::nullopt;
    }
    if (mode == UpscaleMode::ultra) {
        // NVIDIA's Ultra Quality, 0.77 of each side, which drivers often do not name a size for: DLSS takes any size
        // between Quality's and the one shown.
        constexpr double kUltra = 0.77;
        return PictureSize{.width = static_cast<std::uint32_t>(std::ceil(shown.width * kUltra)),
                           .height = static_cast<std::uint32_t>(std::ceil(shown.height * kUltra))};
    }
    NVSDK_NGX_Parameter_SetUI(capabilities_, NVSDK_NGX_Parameter_Width, shown.width);
    NVSDK_NGX_Parameter_SetUI(capabilities_, NVSDK_NGX_Parameter_Height, shown.height);
    NVSDK_NGX_Parameter_SetI(capabilities_, NVSDK_NGX_Parameter_PerfQualityValue, qualityOf(mode));
    NVSDK_NGX_Parameter_SetI(capabilities_, NVSDK_NGX_Parameter_RTXValue, 0);  // older DLSS DLLs expect it set
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): NGX gives its function as a void pointer
    const auto tell = reinterpret_cast<PFN_NVSDK_NGX_DLSS_GetOptimalSettingsCallback>(callback);
    PictureSize best;
    if (failed(tell(capabilities_)) ||
        failed(NVSDK_NGX_Parameter_GetUI(capabilities_, NVSDK_NGX_Parameter_OutWidth, &best.width)) ||
        failed(NVSDK_NGX_Parameter_GetUI(capabilities_, NVSDK_NGX_Parameter_OutHeight, &best.height))) {
        return std::nullopt;
    }
    return best;
}

bool Dlss::smooth(ID3D12GraphicsCommandList *list, std::size_t eye, const UpscalePicture &picture) {
    if (!started_ || parameters_ == nullptr) {
        return false;
    }
    if (picture.mode != mode_ || picture.drawn != drawn_ || picture.shown != shown_) {
        releaseFeatures();
        mode_ = picture.mode;
        drawn_ = picture.drawn;
        shown_ = picture.shown;
    }
    if (features_.at(eye) == nullptr && !create(list, eye, picture)) {
        return false;
    }
    NVSDK_NGX_D3D12_DLSS_Eval_Params call{};
    call.Feature.pInColor = picture.picture;
    call.Feature.pInOutput = picture.smoothed;
    call.pInDepth = picture.depth;
    call.pInMotionVectors = picture.motion;
    // As the picture's content was moved, in pixels of the size drawn, x to the right and y down. Found by trying, in
    // the fake game's dlaa run: a still wall is sharp and steady with these signs, and blurred and unsteady with the
    // others (twice the pixels between its stripes, four times the change between two frames).
    call.InJitterOffsetX = static_cast<float>(picture.shift.x);
    call.InJitterOffsetY = static_cast<float>(picture.shift.y);
    call.InRenderSubrectDimensions = {.Width = picture.drawn.width, .Height = picture.drawn.height};
    call.InReset = picture.fresh ? 1 : 0;
    call.InMVScaleX = 1.0f;  // the motion is in pixels of the size drawn already, as DLSS wants it
    call.InMVScaleY = 1.0f;
    const NVSDK_NGX_Result result = NGX_D3D12_EVALUATE_DLSS_EXT(list, features_.at(eye), parameters_, &call);
    if (failed(result)) {
        log::info("dlss: the picture of eye {} could not be smoothed: {}", eye, nameOf(result));
        return false;
    }
    return true;
}

// DLSS for one eye's pictures of this size, enlarged or not (DLAA). The picture is the game's finished one, 8 bits a
// colour in sRGB values, which DLSS takes as it is when it is not told of a high range; the depth is reversed; the
// motion is of the size drawn and has no shift in it.
bool Dlss::create(ID3D12GraphicsCommandList *list, std::size_t eye, const UpscalePicture &picture) {
    NVSDK_NGX_DLSS_Create_Params wanted{};
    wanted.Feature = {.InWidth = picture.drawn.width,
                      .InHeight = picture.drawn.height,
                      .InTargetWidth = picture.shown.width,
                      .InTargetHeight = picture.shown.height,
                      .InPerfQualityValue = qualityOf(picture.mode)};
    wanted.InFeatureCreateFlags =
        static_cast<int>(static_cast<unsigned int>(NVSDK_NGX_DLSS_Feature_Flags_MVLowRes) |
                         static_cast<unsigned int>(NVSDK_NGX_DLSS_Feature_Flags_DepthInverted));
    // Every choice with the same model, K, NVIDIA's default for DLAA, Quality and Balanced (nvsdk_ngx_defs.h): its
    // default for Performance, M, took more of the graphics card than Quality in the bench, and 992 MB against 663
    // (2026-12-21), where fewer pixels drawn should cost less. Set as DLSS is made, not in a frame.
    for (const char *const preset :
         {NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Quality,
          NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Balanced, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance,
          NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraQuality}) {
        NVSDK_NGX_Parameter_SetUI(parameters_, preset, NVSDK_NGX_DLSS_Hint_Render_Preset_K);
    }
    const NVSDK_NGX_Result result = NGX_D3D12_CREATE_DLSS_EXT(list, 1, 1, &features_.at(eye), parameters_, &wanted);
    if (failed(result)) {
        features_.at(eye) = nullptr;
        log::info("dlss: no DLSS for pictures of {} x {} shown at {} x {}: {}", picture.drawn.width,
                  picture.drawn.height, picture.shown.width, picture.shown.height, nameOf(result));
        return false;
    }
    return true;
}

std::uint64_t Dlss::memory() const {
    void *callback = nullptr;
    unsigned long long bytes = 0;
    if (capabilities_ == nullptr) {
        return 0;
    }
    NVSDK_NGX_Parameter_GetVoidPointer(capabilities_, NVSDK_NGX_Parameter_DLSSGetStatsCallback, &callback);
    if (callback == nullptr) {
        return 0;
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): NGX gives its function as a void pointer
    const auto tell = reinterpret_cast<PFN_NVSDK_NGX_DLSS_GetStatsCallback>(callback);
    if (failed(tell(capabilities_))) {
        return 0;
    }
    NVSDK_NGX_Parameter_GetULL(capabilities_, NVSDK_NGX_Parameter_SizeInBytes, &bytes);
    return bytes;
}

void Dlss::releaseFeatures() {
    for (NVSDK_NGX_Handle *&feature : features_) {
        if (feature != nullptr) {
            NVSDK_NGX_D3D12_ReleaseFeature(feature);
            feature = nullptr;
        }
    }
}

void Dlss::stop() {
    if (!started_) {
        return;
    }
    releaseFeatures();
    if (parameters_ != nullptr) {
        NVSDK_NGX_D3D12_DestroyParameters(parameters_);
        parameters_ = nullptr;
    }
    if (capabilities_ != nullptr) {
        NVSDK_NGX_D3D12_DestroyParameters(capabilities_);
        capabilities_ = nullptr;
    }
    NVSDK_NGX_D3D12_Shutdown1(device_.Get());
    device_.Reset();
    started_ = false;
    drawn_ = {};
    shown_ = {};
}

}  // namespace dtvr::stereo
