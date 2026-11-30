#pragma once

#include <windows.h>

#include <array>
#include <optional>

#include "config/AppConfig.h"

namespace lwe {

enum class HotkeyStatus : uint8_t {
    Unset,       // no hotkey for this action
    Disabled,    // raccourcis desactives
    Registered,  // actif
    Conflict,    // already taken by another application (RegisterHotKey refused)
};

// Global hotkeys (RegisterHotKey) received by the control window as WM_HOTKEY.
class HotkeyManager {
public:
    ~HotkeyManager() { UnregisterAll(); }

    // (Re)registers all hotkeys; the state of each one can be queried afterwards.
    void Apply(HWND window, const HotkeySettings& settings);
    void UnregisterAll();

    HotkeyStatus Status(HotkeyAction action) const noexcept { return status_[static_cast<size_t>(action)]; }
    // Action matching the identifier received in WM_HOTKEY.
    std::optional<HotkeyAction> ActionFor(WPARAM id) const noexcept;

private:
    static constexpr int kFirstId = 0x5100;

    HWND window_ = nullptr;
    std::array<bool, kHotkeyActionCount> registered_{};
    std::array<HotkeyStatus, kHotkeyActionCount> status_{};
};

}  // namespace lwe
