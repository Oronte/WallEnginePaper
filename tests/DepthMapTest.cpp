// 2.5D parallax tests: matching depth map, preparation (range, inversion, edges), zoom, steps.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

#include "TestUtil.h"
#include "wallpaper/scene/DepthMap.h"

using namespace lwe;
using lwe::test::Check;

namespace {

void Touch(const std::filesystem::path& file) {
    std::ofstream(file, std::ios::binary) << "x";
}

float At(const std::vector<float>& d, uint32_t w, uint32_t x, uint32_t y) {
    return d[static_cast<size_t>(y) * w + x];
}

}  // namespace

void RunDepthMapTests() {
    lwe::test::Section("2.5D parallax (depth map)");

    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::filesystem::path dir = std::filesystem::path(temp) / L"lwe-depth-test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    Touch(dir / L"Photo.jpg");
    Touch(dir / L"Photo_depth.png");
    Touch(dir / L"view.png");
    Touch(dir / L"view.depth.png");
    Touch(dir / L"alone.png");
    Touch(dir / L"orphan_depth.png");  // no "orphan.*" image: an ordinary wallpaper

    Check(FindDepthMap(dir / L"Photo.jpg") == dir / L"Photo_depth.png", "photo.jpg -> photo_depth.png");
    Check(FindDepthMap(dir / L"view.png") == dir / L"view.depth.png", "view.png -> view.depth.png");
    Check(FindDepthMap(dir / L"alone.png").empty(), "image without a map: nothing");
    Check(FindDepthMap(dir / L"Photo_depth.png").empty(), "a map has no map of its own");
    Check(IsDepthMapFile(dir / L"Photo_depth.png"), "photo_depth.png recognized as a map (hidden from the library)");
    Check(IsDepthMapFile(dir / L"view.depth.png"), "view.depth.png recognized as a map");
    Check(!IsDepthMapFile(dir / L"Photo.jpg"), "the image itself is not a map");
    Check(!IsDepthMapFile(dir / L"orphan_depth.png"), "*_depth.png without a matching image: ordinary wallpaper");
    Check(!IsDepthMapFile(dir / L"notes_depth.txt"), "non-image extension ignored");
    std::filesystem::remove_all(dir, ec);

    // Range: 1st - 99th percentiles stretched to [0, 1], an outlier pixel does not crush the range.
    {
        const uint32_t w = 20, h = 10;
        std::vector<float> d(w * h);
        for (uint32_t i = 0; i < w * h; ++i) d[i] = 0.4f + 0.2f * static_cast<float>(i % w) / (w - 1);
        d[5] = 50.0f;  // outlier
        PrepareDepth(d, w, h, false, 0, 0);
        const auto [lo, hi] = std::minmax_element(d.begin(), d.end());
        Check(*lo == 0.0f && *hi == 1.0f, "range stretched to [0, 1]");
        Check(std::fabs(At(d, w, 10, 3) - 10.0f / 19.0f) < 0.06f, "intermediate value proportional (outlier ignored)");
        std::vector<float> inv(w * h);
        for (uint32_t i = 0; i < w * h; ++i) inv[i] = 0.4f + 0.2f * static_cast<float>(i % w) / (w - 1);
        PrepareDepth(inv, w, h, true, 0, 0);
        Check(At(inv, w, 0, 2) == 1.0f && At(inv, w, w - 1, 2) == 0.0f, "inversion: bright = far");
        std::vector<float> flat(w * h, 0.7f);
        PrepareDepth(flat, w, h, false, 2, 2);
        Check(std::all_of(flat.begin(), flat.end(), [](float v) { return std::fabs(v - 0.5f) < 1e-5f; }),
              "uniform map: a single plane at mid depth");
    }

    // Edges: a near object (square at 1) on a background at 0 grows after dilation, then the step is smoothed.
    {
        const uint32_t w = 40, h = 40;
        std::vector<float> d(w * h, 0.0f);
        for (uint32_t y = 15; y < 25; ++y)
            for (uint32_t x = 15; x < 25; ++x) d[y * w + x] = 1.0f;
        std::vector<float> dilated = d;
        PrepareDepth(dilated, w, h, false, 2, 0);
        Check(At(dilated, w, 13, 20) == 1.0f && At(dilated, w, 12, 20) == 0.0f, "2 px dilation: the foreground grows");
        Check(At(dilated, w, 20, 20) == 1.0f, "inside of the object untouched");
        std::vector<float> smooth = d;
        PrepareDepth(smooth, w, h, false, 2, 2);
        float maxStep = 0.0f;
        for (uint32_t x = 1; x < w; ++x) maxStep = std::max(maxStep, std::fabs(At(smooth, w, x, 20) - At(smooth, w, x - 1, 20)));
        Check(maxStep < 0.35f, "blur: no more hard step between two planes");
        Check(At(smooth, w, 20, 20) > 0.99f && At(smooth, w, 2, 2) < 0.01f, "planes far from the edge unchanged");
    }

    // Cover zoom: the visible margin (1 - 1/zoom) / 2 covers the largest displacement.
    for (const float focus : {0.0f, 0.5f, 1.0f}) {
        const float shift = 0.06f;
        const float zoom = DepthCoverZoom(shift, focus);
        const float reach = shift * std::max(focus, 1.0f - focus);
        Check((1.0f - 1.0f / zoom) * 0.5f >= reach - 1e-6f, "zoom large enough: no edge revealed");
    }
    Check(DepthCoverZoom(0.0f, 0.5f) == 1.0f, "no relief: no zoom");
    Check(DepthCoverZoom(0.06f, 0.5f) < DepthCoverZoom(0.06f, 0.0f), "focus in the middle: smaller zoom");
    Check(DepthSearchSteps(0.0f) == 8 && DepthSearchSteps(1000.0f) == 64, "search steps clamped (8 to 64)");
    Check(DepthSearchSteps(60.0f) == 40, "~1.5 px per step");
}
