// WallEnginePaperTaskbar.dll: loaded into explorer.exe through the XAML diagnostics interface
// (InitializeXamlDiagnosticsEx, same technique as TranslucentTB). The Windows 11 taskbar draws its background
// in XAML ("BackgroundFill", "BackgroundStroke" under Taskbar.TaskbarBackground). This hook replaces that
// brush with the look the application publishes for each taskbar (shared memory, see TaskbarHookIds.h):
// solid color, transparent color or acrylic blur. Without the shared memory, Windows' own brush comes back.
// Kept minimal on purpose: every exception is swallowed, Explorer must never crash because of us.
#include <unknwn.h>
#include <ocidl.h>
#include <xamlOM.h>
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
#undef GetCurrentTime  // windows.h macro clashing with the XAML projection

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "system/TaskbarHookIds.h"

namespace {

namespace wux = winrt::Windows::UI::Xaml;
namespace wuc = winrt::Windows::UI::Core;
using lwe::TaskbarLookEntry;
using lwe::TaskbarLooks;

std::atomic<bool> g_started{false};

TaskbarLooks ReadLooks() {
    TaskbarLooks looks{};
    if (HANDLE mapping = OpenFileMappingW(FILE_MAP_READ, FALSE, lwe::kTaskbarLooksMapping)) {
        if (const void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, sizeof(TaskbarLooks))) {
            std::memcpy(&looks, view, sizeof(looks));
            UnmapViewOfFile(view);
        }
        CloseHandle(mapping);
    }
    if (looks.count > std::size(looks.entries)) {
        looks.count = 0;
    }
    return looks;
}

winrt::Windows::UI::Color ToColor(const float (&rgba)[4], bool opaque) {
    const auto byte = [](float v) { return static_cast<uint8_t>(std::lround((v < 0 ? 0 : v > 1 ? 1 : v) * 255.0f)); };
    return {opaque ? uint8_t{255} : byte(rgba[3]), byte(rgba[0]), byte(rgba[1]), byte(rgba[2])};
}

// Brush for an accent (0 Normal is handled by the caller: Windows' own brush).
wux::Media::Brush MakeBrush(const TaskbarLookEntry& look) {
    switch (look.accent) {
    case 1: return wux::Media::SolidColorBrush(ToColor(look.color, true));
    case 3:  // Blur: acrylic without its luminosity layer, i.e. a plain blur under the tint
    case 4: {
        wux::Media::AcrylicBrush acrylic;
        acrylic.BackgroundSource(wux::Media::AcrylicBackgroundSource::Backdrop);  // like Windows: HostBackdrop falls back here
        winrt::Windows::UI::Color tint = ToColor(look.color, true);
        acrylic.TintColor(tint);
        acrylic.TintOpacity(look.color[3]);
        if (look.accent == 3) {
            acrylic.TintLuminosityOpacity(winrt::Windows::Foundation::IReference<double>(0.0));
        }
        acrylic.FallbackColor(ToColor(look.color, false));  // transparency effects off, battery saver
        return acrylic;
    }
    default: return wux::Media::SolidColorBrush(ToColor(look.color, false));  // 2 Clear
    }
}

bool InTaskbar(const wux::DependencyObject& element) {
    auto parent = wux::Media::VisualTreeHelper::GetParent(element);
    for (int depth = 0; parent && depth < 12; ++depth) {
        if (winrt::get_class_name(parent) == L"Taskbar.TaskbarBackground") {
            return true;
        }
        parent = wux::Media::VisualTreeHelper::GetParent(parent);
    }
    return false;
}

// Several copies can live in one Explorer (the application was updated without Explorer restarting): only
// the newest one, by the date in its file name, draws; the others stop. Shared value, kept while a copy lives.
volatile LONG64* NewestCopy() {
    static volatile LONG64* newest = []() -> volatile LONG64* {
        HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(LONG64),
                                            L"Local\\WallEnginePaper.TaskbarHookNewest");
        return mapping ? static_cast<volatile LONG64*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(LONG64)))
                       : nullptr;
    }();
    return newest;
}

LONG64 g_ownStamp = 0;

void ClaimNewest(LONG64 stamp) {
    g_ownStamp = stamp;
    if (volatile LONG64* newest = NewestCopy()) {
        for (LONG64 seen = *newest; seen < stamp;) {
            const LONG64 previous = InterlockedCompareExchange64(newest, stamp, seen);
            if (previous == seen) {
                break;
            }
            seen = previous;
        }
    }
}

bool Retired() {
    const volatile LONG64* newest = NewestCopy();
    return newest && *newest > g_ownStamp;
}

// "WallEnginePaperTaskbar-<date>.dll": each copy of the hook announces itself under its own name.
std::wstring OwnFileName() {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&OwnFileName), &self);
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(self, path, MAX_PATH);
    const wchar_t* name = std::wcsrchr(path, L'\\');
    return name ? name + 1 : path;
}

class Watcher : public winrt::implements<Watcher, IVisualTreeServiceCallback2> {
public:
    explicit Watcher(winrt::com_ptr<IXamlDiagnostics> diagnostics) : diagnostics_(std::move(diagnostics)) {}

    HRESULT STDMETHODCALLTYPE OnVisualTreeChange(ParentChildRelation, VisualElement element,
                                                 VisualMutationType mutation) noexcept override {
        try {
            if (mutation != Add) {
                return S_OK;
            }
            if (element.Type && std::wcscmp(element.Type, L"Windows.UI.Xaml.Hosting.DesktopWindowXamlSource") == 0) {
                AddSource(element.Handle);
                return S_OK;
            }
            const bool fill = element.Name && std::wcscmp(element.Name, L"BackgroundFill") == 0;
            const bool stroke = element.Name && std::wcscmp(element.Name, L"BackgroundStroke") == 0;
            if (!fill && !stroke) {
                return S_OK;
            }
            const auto shape = FromHandle(element.Handle).try_as<wux::Shapes::Shape>();
            if (!shape) {
                return S_OK;
            }
            auto state = std::make_shared<ShapeState>();
            state->shape = winrt::make_weak(shape);
            state->dispatcher = shape.Dispatcher();
            state->fill = fill;
            Run(state->dispatcher, [self = get_strong(), state]() {
                const auto shape = state->shape.get();
                if (Retired() || !shape || !InTaskbar(shape)) {
                    return;
                }
                if (!Original(shape, *state)) {
                    RememberOriginal(shape, *state, shape.Fill());
                }
                {
                    std::lock_guard lock(self->mutex_);
                    self->shapes_.push_back(state);
                }
                self->ApplyLook(*state, ReadLooks());
            });
        } catch (...) {
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept override {
        return S_OK;
    }

    // Own thread, not a XAML timer (a taskbar's UI thread goes away when Explorer rebuilds it). Changes apply
    // within 100 ms; every second the looks are checked again (Explorer resets brushes on theme changes).
    void PollForever() {
        TaskbarLooks last{};
        for (uint32_t tick = 0;; ++tick) {
            if (Retired()) {
                return;  // the newer copy re-applies over our brushes
            }
            const TaskbarLooks looks = ReadLooks();
            if (std::memcmp(&looks, &last, sizeof(looks)) != 0 || tick % 10 == 0) {
                last = looks;
                ApplyAll(looks);
            }
            Sleep(100);
        }
    }

private:
    struct ShapeState {
        winrt::weak_ref<wux::Shapes::Shape> shape;
        wuc::CoreDispatcher dispatcher{nullptr};  // agile: usable from the polling thread
        bool fill = true;                          // BackgroundFill (look) or BackgroundStroke (top line)
        // Touched on the UI thread only:
        wux::Media::Brush applied{nullptr};   // brush we set last
        wux::Media::Brush original{nullptr};  // Windows' brush, only when Tag is taken (see RememberOriginal)
        TaskbarLookEntry look{};              // look applied last (accent 0 = Windows' brush)
    };

    // Windows' brush is kept on the element itself (Tag): every copy of the hook, older or newer, finds the same
    // one, even after another copy replaced the Fill.
    static wux::Media::Brush Original(const wux::Shapes::Shape& shape, const ShapeState& state) {
        if (const auto brush = shape.Tag().try_as<wux::Media::Brush>()) {
            return brush;
        }
        return state.original;
    }
    static void RememberOriginal(const wux::Shapes::Shape& shape, ShapeState& state, const wux::Media::Brush& brush) {
        if (!shape.Tag() || shape.Tag().try_as<wux::Media::Brush>()) {
            shape.Tag(brush);
        } else {
            state.original = brush;  // Tag used by Windows: kept by this copy only
        }
    }
    struct Source {
        winrt::weak_ref<wux::Hosting::DesktopWindowXamlSource> source;
        HWND taskbar = nullptr;
    };

    winrt::Windows::Foundation::IInspectable FromHandle(InstanceHandle handle) {
        winrt::Windows::Foundation::IInspectable object;
        diagnostics_->GetIInspectableFromHandle(handle, reinterpret_cast<::IInspectable**>(winrt::put_abi(object)));
        return object;
    }

    template <typename F>
    static bool Run(const wuc::CoreDispatcher& dispatcher, F action) {
        try {
            if (dispatcher.HasThreadAccess()) {
                action();
            } else {
                dispatcher.RunAsync(wuc::CoreDispatcherPriority::Normal, [action]() {
                    try {
                        action();
                    } catch (...) {
                    }
                });
            }
            return true;
        } catch (...) {
            return false;  // UI thread gone
        }
    }

    // Each taskbar is a XAML island: its source gives the window, hence the screen.
    void AddSource(InstanceHandle handle) {
        const auto source = FromHandle(handle).try_as<wux::Hosting::DesktopWindowXamlSource>();
        if (!source) {
            return;
        }
        HWND island = nullptr;
        if (FAILED(source.as<IDesktopWindowXamlSourceNative>()->get_WindowHandle(&island)) || !island) {
            return;
        }
        std::lock_guard lock(sourcesMutex_);
        sources_.push_back({winrt::make_weak(source), GetAncestor(island, GA_ROOT)});
    }

    HWND TaskbarOf(const wux::UIElement& shape) {
        const auto root = shape.XamlRoot();
        std::lock_guard lock(sourcesMutex_);
        for (const auto& entry : sources_) {
            const auto source = entry.source.get();
            const auto content = source ? source.Content() : nullptr;
            if (content && root && content.XamlRoot() == root) {
                return entry.taskbar;
            }
        }
        return nullptr;
    }

    // On the shape's UI thread.
    void ApplyLook(ShapeState& state, const TaskbarLooks& looks) {
        const auto shape = state.shape.get();
        if (!shape) {
            return;
        }
        TaskbarLookEntry look{};  // Normal when the application is not running or this taskbar is unknown
        const HWND taskbar = TaskbarOf(shape);
        for (uint32_t i = 0; i < looks.count; ++i) {
            if (looks.entries[i].taskbar == reinterpret_cast<uint64_t>(taskbar)) {
                look = looks.entries[i];
            }
        }
        if (!taskbar && looks.count > 0) {
            look = looks.entries[0];  // source not seen (yet): main taskbar's look
        }
        look.taskbar = 0;
        const auto current = shape.Fill();
        if (state.applied && current != state.applied) {
            RememberOriginal(shape, state, current);  // Explorer set a new brush of its own (theme change)
        }
        if (std::memcmp(&look, &state.look, sizeof(look)) == 0 && current == state.applied) {
            return;
        }
        const wux::Media::Brush brush =
            look.accent == 0 ? Original(shape, state)
            : state.fill     ? MakeBrush(look)
                             : wux::Media::SolidColorBrush(winrt::Windows::UI::Colors::Transparent());
        if (!brush) {
            return;
        }
        state.look = look;
        state.applied = brush;
        shape.Fill(brush);
        shape.Opacity(1.0);  // an earlier build of the hook hid the shapes this way
    }

    void ApplyAll(const TaskbarLooks& looks) {
        std::lock_guard lock(mutex_);
        std::erase_if(shapes_, [&](const std::shared_ptr<ShapeState>& state) {
            if (!state->shape.get()) {
                return true;
            }
            return !Run(state->dispatcher, [self = get_strong(), state, looks]() { self->ApplyLook(*state, looks); });
        });
    }

    winrt::com_ptr<IXamlDiagnostics> diagnostics_;
    std::mutex mutex_;
    std::vector<std::shared_ptr<ShapeState>> shapes_;
    std::mutex sourcesMutex_;
    std::vector<Source> sources_;
};

winrt::com_ptr<Watcher> g_watcher;

class TapSite : public winrt::implements<TapSite, IObjectWithSite> {
public:
    HRESULT STDMETHODCALLTYPE SetSite(IUnknown* site) noexcept override {
        site_.copy_from(site);
        if (!site || g_started.exchange(true)) {
            return S_OK;
        }
        try {
            const auto diagnostics = site_.as<IXamlDiagnostics>();
            const std::wstring name = OwnFileName();
            CreateEventW(nullptr, TRUE, FALSE, lwe::TaskbarHookLoadedEvent(name).c_str());  // for Explorer's lifetime
            const size_t dash = name.rfind(L'-');
            ClaimNewest(dash == std::wstring::npos ? 0 : _wcstoi64(name.c_str() + dash + 1, nullptr, 10));
            g_watcher = winrt::make_self<Watcher>(diagnostics);
            std::thread([]() { g_watcher->PollForever(); }).detach();
            // AdviseVisualTreeChange deadlocks when called from SetSite: from a thread of its own.
            std::thread([diagnostics]() {
                diagnostics.as<IVisualTreeService3>()->AdviseVisualTreeChange(g_watcher.get());
            }).detach();
        } catch (...) {
            return winrt::to_hresult();
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetSite(REFIID riid, void** out) noexcept override {
        return site_ ? site_->QueryInterface(riid, out) : E_FAIL;
    }

private:
    winrt::com_ptr<IUnknown> site_;
};

class Factory : public winrt::implements<Factory, IClassFactory> {
public:
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID riid, void** out) noexcept override {
        if (outer) {
            return CLASS_E_NOAGGREGATION;
        }
        try {
            return winrt::make_self<TapSite>()->QueryInterface(riid, out);
        } catch (...) {
            return winrt::to_hresult();
        }
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) noexcept override { return S_OK; }
};

}  // namespace

STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void** out) {
    if (clsid != lwe::kTaskbarHookClsid) {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    try {
        return winrt::make_self<Factory>()->QueryInterface(riid, out);
    } catch (...) {
        return winrt::to_hresult();
    }
}

// Never unloaded: XAML may still hold our callbacks.
STDAPI DllCanUnloadNow() {
    return S_FALSE;
}
