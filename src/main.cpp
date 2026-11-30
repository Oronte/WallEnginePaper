#include <windows.h>

#include "app/Application.h"

int APIENTRY wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int) {
    // The manifest already declares Per-Monitor V2; this call covers running without the manifest
    // (it harmlessly fails when DPI awareness is already set).
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HeapSetInformation(nullptr, HeapEnableTerminationOnCorruption, nullptr, 0);

    lwe::Application app(instance, lwe::ParseCommandLine());
    return app.Run();
}
