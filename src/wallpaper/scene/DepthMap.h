#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace lwe {

// 2.5D parallax of an image from a depth map provided next to it (pure logic, tested).
//   photo.jpg  +  photo_depth.png  (or photo.depth.png): bright = near, dark = far (MiDaS /
//   Depth Anything convention); "Invert depth" for a distance map (bright = far).

// Depth map matching an image, or an empty path.
std::filesystem::path FindDepthMap(const std::filesystem::path& image);

// True when `file` is the depth map of another image in the same folder (not to be listed as a wallpaper).
bool IsDepthMapFile(const std::filesystem::path& file);

// Prepares a map (any values, w x h) for rendering:
//  - values stretched between the 1st and 99th percentiles to [0, 1], optional inversion;
//  - dilation of the near areas (`dilateRadius` pixels): the foreground slightly overflows onto the background,
//    so that the unavoidable stretching at the edges of an object falls into the blurred background, not on it;
//  - blur (two separable box passes, `blurRadius` pixels): no steps between two depths.
void PrepareDepth(std::vector<float>& depth, uint32_t width, uint32_t height, bool invert, int dilateRadius,
                  int blurRadius);

// Zoom guaranteeing that no edge shows when a point moves by at most `shift` (fraction of the image)
// times its distance to the focus depth `focus`.
float DepthCoverZoom(float shift, float focus);

// Number of relief search steps for a maximal displacement of `maxShiftPixels` pixels.
int DepthSearchSteps(float maxShiftPixels);

}  // namespace lwe
