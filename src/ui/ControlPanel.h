#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "ui/UiStyle.h"

namespace lwe {

class IAppServices;
class ControlPanelViews;

// WallEnginePaper configuration window: a classic Win32 window (dark title bar), a dedicated flip
// swap chain on the shared device, and Dear ImGui for the content.
// Created when opened and destroyed when closed: no memory or GPU used while it is closed.
class ControlPanel {
public:
    ControlPanel(HINSTANCE instance, IAppServices& services);
    ~ControlPanel();
    ControlPanel(const ControlPanel&) = delete;
    ControlPanel& operator=(const ControlPanel&) = delete;

    bool Create(std::wstring& error);
    void Show();
    bool IsVisible() const;
    bool CloseRequested() const noexcept { return closeRequested_; }
    HWND Window() const noexcept { return window_; }

    // Builds and presents one UI frame. Returns false when the GPU was lost.
    bool RenderFrame(float deltaSeconds);

    // Tools (README captures, tests): tab to show, shader to open in the editor, PNG capture
    // of the next frame of the window.
    void SelectTab(std::wstring_view tab);
    void EditShader(const std::filesystem::path& file);
    void RequestCapture(std::filesystem::path file) { capturePath_ = std::move(file); }

private:
    static LRESULT CALLBACK StaticWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    bool CreateSwapChain(std::wstring& error);
    void ResizeSwapChain();
    void ApplyDpi();
    float DpiScale() const;

    HINSTANCE instance_;
    IAppServices& services_;
    HWND window_ = nullptr;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> renderTarget_;
    std::unique_ptr<ControlPanelViews> views_;
    ui::Fonts fonts_;
    bool imguiReady_ = false;

    bool closeRequested_ = false;
    bool resizePending_ = false;
    bool dpiPending_ = false;
    bool inFrame_ = false;
    bool inSizeMove_ = false;
    std::filesystem::path capturePath_;
};

}  // namespace lwe
