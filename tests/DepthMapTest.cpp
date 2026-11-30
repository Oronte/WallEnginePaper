// Tests de la parallaxe 2.5D : carte de profondeur associee, preparation (plage, inversion, bords), zoom, pas.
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
    lwe::test::Section("Parallaxe 2.5D (carte de profondeur)");

    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::filesystem::path dir = std::filesystem::path(temp) / L"lwe-depth-test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    Touch(dir / L"Photo.jpg");
    Touch(dir / L"Photo_depth.png");
    Touch(dir / L"vue.png");
    Touch(dir / L"vue.depth.png");
    Touch(dir / L"seule.png");
    Touch(dir / L"orpheline_depth.png");  // pas d'image « orpheline.* » : c'est un fond ordinaire

    Check(FindDepthMap(dir / L"Photo.jpg") == dir / L"Photo_depth.png", "photo.jpg -> photo_depth.png");
    Check(FindDepthMap(dir / L"vue.png") == dir / L"vue.depth.png", "vue.png -> vue.depth.png");
    Check(FindDepthMap(dir / L"seule.png").empty(), "image sans carte : rien");
    Check(FindDepthMap(dir / L"Photo_depth.png").empty(), "une carte n'a pas elle-meme de carte");
    Check(IsDepthMapFile(dir / L"Photo_depth.png"), "photo_depth.png reconnue comme carte (masquee de la bibliotheque)");
    Check(IsDepthMapFile(dir / L"vue.depth.png"), "vue.depth.png reconnue comme carte");
    Check(!IsDepthMapFile(dir / L"Photo.jpg"), "l'image elle-meme n'est pas une carte");
    Check(!IsDepthMapFile(dir / L"orpheline_depth.png"), "*_depth.png sans image associee : fond ordinaire");
    Check(!IsDepthMapFile(dir / L"notes_depth.txt"), "extension non image ignoree");
    std::filesystem::remove_all(dir, ec);

    // Plage : centiles 1 % - 99 % etires vers [0, 1], un pixel aberrant n'ecrase pas la plage.
    {
        const uint32_t w = 20, h = 10;
        std::vector<float> d(w * h);
        for (uint32_t i = 0; i < w * h; ++i) d[i] = 0.4f + 0.2f * static_cast<float>(i % w) / (w - 1);
        d[5] = 50.0f;  // aberrant
        PrepareDepth(d, w, h, false, 0, 0);
        const auto [lo, hi] = std::minmax_element(d.begin(), d.end());
        Check(*lo == 0.0f && *hi == 1.0f, "plage etiree vers [0, 1]");
        Check(std::fabs(At(d, w, 10, 3) - 10.0f / 19.0f) < 0.06f, "valeur intermediaire proportionnelle (aberrant ignore)");
        std::vector<float> inv(w * h);
        for (uint32_t i = 0; i < w * h; ++i) inv[i] = 0.4f + 0.2f * static_cast<float>(i % w) / (w - 1);
        PrepareDepth(inv, w, h, true, 0, 0);
        Check(At(inv, w, 0, 2) == 1.0f && At(inv, w, w - 1, 2) == 0.0f, "inversion : clair = loin");
        std::vector<float> flat(w * h, 0.7f);
        PrepareDepth(flat, w, h, false, 2, 2);
        Check(std::all_of(flat.begin(), flat.end(), [](float v) { return std::fabs(v - 0.5f) < 1e-5f; }),
              "carte uniforme : plan unique a mi-profondeur");
    }

    // Bords : un objet proche (carre a 1) sur un fond a 0 deborde apres dilatation, puis la marche est adoucie.
    {
        const uint32_t w = 40, h = 40;
        std::vector<float> d(w * h, 0.0f);
        for (uint32_t y = 15; y < 25; ++y)
            for (uint32_t x = 15; x < 25; ++x) d[y * w + x] = 1.0f;
        std::vector<float> dilated = d;
        PrepareDepth(dilated, w, h, false, 2, 0);
        Check(At(dilated, w, 13, 20) == 1.0f && At(dilated, w, 12, 20) == 0.0f, "dilatation de 2 px : le premier plan deborde");
        Check(At(dilated, w, 20, 20) == 1.0f, "interieur de l'objet intact");
        std::vector<float> smooth = d;
        PrepareDepth(smooth, w, h, false, 2, 2);
        float maxStep = 0.0f;
        for (uint32_t x = 1; x < w; ++x) maxStep = std::max(maxStep, std::fabs(At(smooth, w, x, 20) - At(smooth, w, x - 1, 20)));
        Check(maxStep < 0.35f, "flou : plus de marche brutale entre deux plans");
        Check(At(smooth, w, 20, 20) > 0.99f && At(smooth, w, 2, 2) < 0.01f, "plans eloignes du bord inchanges");
    }

    // Zoom de couverture : la marge visible (1 - 1/zoom) / 2 couvre le plus grand deplacement.
    for (const float focus : {0.0f, 0.5f, 1.0f}) {
        const float shift = 0.06f;
        const float zoom = DepthCoverZoom(shift, focus);
        const float reach = shift * std::max(focus, 1.0f - focus);
        Check((1.0f - 1.0f / zoom) * 0.5f >= reach - 1e-6f, "zoom suffisant : aucun bord devoile");
    }
    Check(DepthCoverZoom(0.0f, 0.5f) == 1.0f, "sans relief : pas de zoom");
    Check(DepthCoverZoom(0.06f, 0.5f) < DepthCoverZoom(0.06f, 0.0f), "mise au point au milieu : zoom plus faible");
    Check(DepthSearchSteps(0.0f) == 8 && DepthSearchSteps(1000.0f) == 64, "pas de recherche bornes (8 a 64)");
    Check(DepthSearchSteps(60.0f) == 40, "~1,5 px par pas");
}
