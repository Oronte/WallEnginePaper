#include "wallpaper/scene/DepthMap.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace lwe {
namespace {

constexpr const wchar_t* kImageExtensions[] = {L".png", L".jpg", L".jpeg", L".bmp", L".webp", L".gif", L".tif", L".tiff"};
constexpr const wchar_t* kSuffixes[] = {L"_depth", L".depth"};

std::wstring Lower(std::wstring text) {
    for (auto& c : text) {
        c = static_cast<wchar_t>(towlower(c));
    }
    return text;
}

bool IsImageExtension(const std::filesystem::path& file) {
    const std::wstring ext = Lower(file.extension().wstring());
    return std::any_of(std::begin(kImageExtensions), std::end(kImageExtensions), [&](const wchar_t* e) { return ext == e; });
}

// Moyenne glissante (fenetre 2r+1, bords repetes) sur une ligne ou une colonne de `count` valeurs espacees de `step`.
void BoxPass(std::vector<float>& data, size_t start, size_t step, size_t count, int radius, std::vector<float>& line) {
    line.resize(count);
    for (size_t i = 0; i < count; ++i) {
        line[i] = data[start + i * step];
    }
    const int n = static_cast<int>(count);
    const auto at = [&](int i) { return line[static_cast<size_t>(std::clamp(i, 0, n - 1))]; };
    float sum = 0.0f;
    for (int i = -radius; i <= radius; ++i) {
        sum += at(i);
    }
    const float scale = 1.0f / static_cast<float>(2 * radius + 1);
    for (int i = 0; i < n; ++i) {
        data[start + static_cast<size_t>(i) * step] = sum * scale;
        sum += at(i + radius + 1) - at(i - radius);
    }
}

// Maximum glissant (fenetre 2r+1), meme parcours que BoxPass.
void MaxPass(std::vector<float>& data, size_t start, size_t step, size_t count, int radius, std::vector<float>& line) {
    line.resize(count);
    for (size_t i = 0; i < count; ++i) {
        line[i] = data[start + i * step];
    }
    const int n = static_cast<int>(count);
    for (int i = 0; i < n; ++i) {
        float best = line[static_cast<size_t>(i)];
        for (int k = std::max(0, i - radius); k <= std::min(n - 1, i + radius); ++k) {
            best = std::max(best, line[static_cast<size_t>(k)]);
        }
        data[start + static_cast<size_t>(i) * step] = best;
    }
}

template <class Pass>
void Separable(std::vector<float>& data, uint32_t width, uint32_t height, int radius, Pass pass) {
    std::vector<float> line;
    for (uint32_t y = 0; y < height; ++y) {
        pass(data, static_cast<size_t>(y) * width, 1, width, radius, line);
    }
    for (uint32_t x = 0; x < width; ++x) {
        pass(data, x, width, height, radius, line);
    }
}

}  // namespace

std::filesystem::path FindDepthMap(const std::filesystem::path& image) {
    if (image.empty() || IsDepthMapFile(image)) {
        return {};
    }
    std::error_code ec;
    const std::filesystem::path folder = image.parent_path();
    const std::wstring stem = image.stem().wstring();
    for (const wchar_t* suffix : kSuffixes) {
        for (const wchar_t* ext : {L".png", L".jpg", L".jpeg", L".bmp", L".tif", L".tiff", L".webp"}) {
            const std::filesystem::path candidate = folder / (stem + suffix + ext);
            if (std::filesystem::is_regular_file(candidate, ec)) {
                return candidate;
            }
        }
    }
    return {};
}

bool IsDepthMapFile(const std::filesystem::path& file) {
    if (!IsImageExtension(file)) {
        return false;
    }
    const std::wstring stem = file.stem().wstring();
    const std::wstring lower = Lower(stem);
    std::error_code ec;
    for (const wchar_t* suffix : kSuffixes) {
        const std::wstring s(suffix);
        if (lower.size() <= s.size() || lower.compare(lower.size() - s.size(), s.size(), s) != 0) {
            continue;
        }
        const std::wstring base = stem.substr(0, stem.size() - s.size());
        for (const wchar_t* ext : kImageExtensions) {
            const std::filesystem::path candidate = file.parent_path() / (base + ext);
            if (std::filesystem::is_regular_file(candidate, ec) && Lower(candidate.filename().wstring()) != Lower(file.filename().wstring())) {
                return true;
            }
        }
    }
    return false;
}

void PrepareDepth(std::vector<float>& depth, uint32_t width, uint32_t height, bool invert, int dilateRadius,
                  int blurRadius) {
    const size_t count = static_cast<size_t>(width) * height;
    if (count == 0 || depth.size() != count) {
        return;
    }
    // Centiles 1 % et 99 % : quelques pixels aberrants n'ecrasent pas toute la plage.
    std::vector<float> sorted(depth);
    const size_t lowIndex = (count - 1) / 100;
    const size_t highIndex = (count - 1) - (count - 1) / 100;
    std::nth_element(sorted.begin(), sorted.begin() + static_cast<ptrdiff_t>(lowIndex), sorted.end());
    const float low = sorted[lowIndex];
    std::nth_element(sorted.begin(), sorted.begin() + static_cast<ptrdiff_t>(highIndex), sorted.end());
    const float high = sorted[highIndex];
    const float range = high - low;
    for (float& v : depth) {
        float n = range > 1e-6f ? std::clamp((v - low) / range, 0.0f, 1.0f) : 0.5f;
        v = invert ? 1.0f - n : n;
    }
    if (dilateRadius > 0) {
        Separable(depth, width, height, dilateRadius, MaxPass);
    }
    if (blurRadius > 0) {
        Separable(depth, width, height, blurRadius, BoxPass);
        Separable(depth, width, height, blurRadius, BoxPass);
    }
}

float DepthCoverZoom(float shift, float focus) {
    const float reach = std::fabs(shift) * std::max(std::clamp(focus, 0.0f, 1.0f), 1.0f - std::clamp(focus, 0.0f, 1.0f));
    // Une fois zoome, la marge visible de chaque cote vaut (1 - 1/zoom) / 2 de l'image : elle doit couvrir `reach`.
    return 1.0f / (1.0f - 2.0f * std::min(reach, 0.4f));
}

int DepthSearchSteps(float maxShiftPixels) {
    return std::clamp(static_cast<int>(std::ceil(std::fabs(maxShiftPixels) / 1.5f)), 8, 64);
}

}  // namespace lwe
