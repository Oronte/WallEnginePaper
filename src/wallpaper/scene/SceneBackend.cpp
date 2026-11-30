#include "wallpaper/scene/SceneBackend.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/Win32Util.h"
#include "render/RenderDevice.h"
#include "core/Log.h"
#include "render/TextureLoader.h"
#include "wallpaper/scene/DepthMap.h"

namespace lwe {
namespace {

constexpr float kDefaultParallax = 1.0f;
constexpr float kParallaxEpsilon = 0.0004f;  // en dessous, le deplacement est invisible : pas de redessin
constexpr uint32_t kMaxImageDimension = 8192;
constexpr uint32_t kMaxDepthDimension = 1024;  // la profondeur est floutee : inutile de la garder en pleine resolution

}  // namespace

bool SceneBackend::Initialize(const BackendInitContext& context, std::wstring& error) {
    device_ = &context.device;
    width_ = std::max<uint32_t>(1, context.width);
    height_ = std::max<uint32_t>(1, context.height);
    appearance_.parallax = kDefaultParallax;
    depthPath_ = FindDepthMap(context.desc.source);
    if (!compositor_.Initialize(context.device, error, !depthPath_.empty())) {
        return false;
    }

    auto gif = std::make_unique<GifAnimation>();
    std::wstring gifError;
    if (gif->Load(context.desc.source, gifError)) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = gif->Width();
        desc.Height = gif->Height();
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        HRESULT hr = device_->Device()->CreateTexture2D(&desc, nullptr, &dynamicTexture_);
        if (SUCCEEDED(hr)) {
            hr = device_->Device()->CreateShaderResourceView(dynamicTexture_.Get(), nullptr, &texture_);
        }
        if (FAILED(hr)) {
            error = L"texture GIF : " + HResultToString(hr);
            return false;
        }
        imageWidth_ = gif->Width();
        imageHeight_ = gif->Height();
        gif_ = std::move(gif);
        UploadGifCanvas();
    } else {
        LoadedTexture image = LoadTextureFromFile(device_->Device(), context.desc.source, kMaxImageDimension);
        if (!image) {
            error = L"image illisible : " + context.desc.source.wstring();
            return false;
        }
        texture_ = image.view;
        imageWidth_ = image.width;
        imageHeight_ = image.height;
    }

    for (const auto& [name, value] : context.desc.params) {
        SetParameter(name, value);
    }
    if (!depthPath_.empty()) {
        std::wstring depthError;
        if (!LoadDepth(depthError)) {
            log::Warn(L"Carte de profondeur ignoree ({}) : {}", depthPath_.filename().wstring(), depthError);
            depthPath_.clear();
        }
    }
    dirty_ = true;
    return true;
}

bool SceneBackend::LoadDepth(std::wstring& error) {
    if (!LoadGrayscalePixels(depthPath_, kMaxDepthDimension, depthRaw_, depthWidth_, depthHeight_)) {
        error = L"image illisible";
        return false;
    }
    if (!UploadDepth()) {
        error = L"texture de profondeur impossible";
        return false;
    }
    log::Info(L"Parallaxe 2.5D : {} ({}x{})", depthPath_.filename().wstring(), depthWidth_, depthHeight_);
    return true;
}

bool SceneBackend::UploadDepth() {
    std::vector<float> depth = depthRaw_;
    // Bords : le premier plan deborde de ~0,4 % de la largeur, puis flou de ~0,3 % (voir PrepareDepth).
    const int dilate = std::max(1, static_cast<int>(depthWidth_ / 250));
    const int blur = std::max(1, static_cast<int>(depthWidth_ / 330));
    PrepareDepth(depth, depthWidth_, depthHeight_, depthInvert_, dilate, blur);
    std::vector<uint16_t> texels(depth.size());
    std::transform(depth.begin(), depth.end(), texels.begin(),
                   [](float v) { return static_cast<uint16_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535.0f)); });
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = depthWidth_;
    desc.Height = depthHeight_;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R16_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA initial{texels.data(), depthWidth_ * 2, 0};
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    if (FAILED(device_->Device()->CreateTexture2D(&desc, &initial, &texture)) ||
        FAILED(device_->Device()->CreateShaderResourceView(texture.Get(), nullptr, &view))) {
        return false;
    }
    depthView_ = view;
    return true;
}

void SceneBackend::UploadGifCanvas() {
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(device_->Context()->Map(dynamicTexture_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        return;
    }
    const auto& canvas = gif_->Canvas();
    const size_t rowBytes = static_cast<size_t>(imageWidth_) * 4;
    for (uint32_t y = 0; y < imageHeight_; ++y) {
        std::memcpy(static_cast<uint8_t*>(mapped.pData) + y * mapped.RowPitch, canvas.data() + y * rowBytes, rowBytes);
    }
    device_->Context()->Unmap(dynamicTexture_.Get(), 0);
}

void SceneBackend::Resize(uint32_t width, uint32_t height) {
    width_ = std::max<uint32_t>(1, width);
    height_ = std::max<uint32_t>(1, height);
    dirty_ = true;
}

bool SceneBackend::Render(ID3D11RenderTargetView* target, const FrameContext& frame) {
    if (!target) {
        return false;
    }
    if (gif_ && gif_->Advance(static_cast<double>(frame.deltaTime) * speed_)) {
        UploadGifCanvas();
        dirty_ = true;
    }
    float px = frame.mouse.parallaxX;
    float py = frame.mouse.parallaxY;
    const bool depth = depthView_ && depthEnabled_;
    if (depth) {
        // Point de vue : souris (x parallaxe) + lente orbite en huit si le mouvement automatique est actif.
        px *= appearance_.parallax;
        py *= appearance_.parallax;
        if (depthAuto_ > 0.0f) {
            autoTime_ += static_cast<double>(frame.deltaTime);
            px += depthAuto_ * static_cast<float>(std::sin(autoTime_ * 0.35));
            py += depthAuto_ * 0.5f * static_cast<float>(std::sin(autoTime_ * 0.7));
        }
    }
    // Mouvement automatique : une image par trame, meme aux points de retournement (sinon la boucle passerait
    // au repos a 10 Hz et l'orbite saccaderait).
    const bool animated = depth && depthAuto_ > 0.0f;
    const bool parallaxMoved = animated || ((depth || appearance_.parallax > 0.0f) &&
                                            (std::fabs(px - drawnParallaxX_) > kParallaxEpsilon ||
                                             std::fabs(py - drawnParallaxY_) > kParallaxEpsilon));
    if (!dirty_ && !parallaxMoved) {
        return false;
    }
    const DepthView view{depthView_.Get(), depthStrength_, depthFocus_, px, py};
    compositor_.Draw(target, width_, height_, texture_.Get(), imageWidth_, imageHeight_, appearance_, px, py,
                     depth ? &view : nullptr);
    drawnParallaxX_ = px;
    drawnParallaxY_ = py;
    dirty_ = false;
    return true;
}

std::vector<ParamDescriptor> SceneBackend::Parameters() const {
    std::vector<ParamDescriptor> params = MediaAppearance::Descriptors(kDefaultParallax);
    if (gif_) {
        params.insert(params.begin(), ParamDescriptor{"speed", "Vitesse de l'animation", ParamKind::Float, 1.0f, 0.1f, 4.0f});
    }
    if (depthView_) {
        params.push_back({"depth", "Relief 3D (carte de profondeur)", ParamKind::Bool, true});
        params.push_back({"depthStrength", "Intensité du relief", ParamKind::Float, 1.0f, 0.0f, 2.0f});
        params.push_back({"depthFocus", "Plan immobile (0 = fond, 1 = premier plan)", ParamKind::Float, 0.5f, 0.0f, 1.0f});
        params.push_back({"depthAuto", "Mouvement automatique", ParamKind::Float, 0.0f, 0.0f, 1.0f});
        params.push_back({"depthInvert", "Inverser la profondeur (carte claire = loin)", ParamKind::Bool, false});
    }
    return params;
}

ParamMap SceneBackend::ParameterValues() const {
    ParamMap values;
    appearance_.Store(values);
    if (gif_) {
        values["speed"] = speed_;
    }
    if (depthView_) {
        values["depth"] = depthEnabled_;
        values["depthStrength"] = depthStrength_;
        values["depthFocus"] = depthFocus_;
        values["depthAuto"] = depthAuto_;
        values["depthInvert"] = depthInvert_;
    }
    return values;
}

void SceneBackend::SetParameter(std::string_view name, const ParamValue& value) {
    const float* number = std::get_if<float>(&value);
    const bool* flag = std::get_if<bool>(&value);
    if (name == "speed") {
        if (number) {
            speed_ = std::clamp(*number, 0.05f, 8.0f);
        }
    } else if (name == "depth") {
        if (flag) depthEnabled_ = *flag;
    } else if (name == "depthStrength") {
        if (number) depthStrength_ = std::clamp(*number, 0.0f, 2.0f);
    } else if (name == "depthFocus") {
        if (number) depthFocus_ = std::clamp(*number, 0.0f, 1.0f);
    } else if (name == "depthAuto") {
        if (number) depthAuto_ = std::clamp(*number, 0.0f, 1.0f);
    } else if (name == "depthInvert") {
        if (flag && *flag != depthInvert_) {
            depthInvert_ = *flag;
            if (!depthRaw_.empty()) {
                UploadDepth();
            }
        }
    } else {
        appearance_.Apply(name, value);
    }
    dirty_ = true;
}

}  // namespace lwe
