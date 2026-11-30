#pragma once

#include <windows.h>

namespace lwe {

struct GlobalPointerState {
    POINT cursor{}; // physical pixels, virtual screen coordinates
    bool valid = false; // false on the secure desktop (UAC, Ctrl+Alt+Del)
    bool primaryDown = false; // primary button (takes swapped buttons into account)
    bool overDesktop = false; // the click targets the desktop, not another application
};

// The desktop icons (SHELLDLL_DefView) receive every mouse event: our surfaces see
// none. So the global pointer state is sampled once per frame, without a hook
// or capture, which works even when the desktop does not have the focus.
class InputForwarder {
public:
    void Update();
    const GlobalPointerState& State() const noexcept { return state_; }

private:
    GlobalPointerState state_;
};

}  // namespace lwe
