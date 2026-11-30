#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace lwe {

// Animated GIF decoded through WIC, then recomposed on the CPU frame by frame (offsets, delays, "disposal"
// methods). Only the sub-images are kept in memory; the full canvas is rebuilt on
// every frame change, then uploaded to the GPU by the backend.
class GifAnimation {
public:
    // false when the file is not an animated GIF (a single frame) or is unreadable.
    bool Load(const std::filesystem::path& file, std::wstring& error);

    uint32_t Width() const noexcept { return width_; }
    uint32_t Height() const noexcept { return height_; }
    size_t FrameCount() const noexcept { return frames_.size(); }

    // Advances by `seconds`; returns true when the canvas changed.
    bool Advance(double seconds);
    const std::vector<uint8_t>& Canvas() const noexcept { return canvas_; }  // RGBA 8 bits

private:
    struct Frame {
        std::vector<uint8_t> rgba;
        uint32_t left = 0;
        uint32_t top = 0;
        uint32_t width = 0;
        uint32_t height = 0;
        double delay = 0.1;
        uint8_t disposal = 0;  // 0/1: keep, 2: clear the area, 3: restore the previous state
    };

    void DrawFrame(size_t index);
    void DisposeFrame(size_t index);

    std::vector<Frame> frames_;
    std::vector<uint8_t> canvas_;
    std::vector<uint8_t> previous_;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    size_t current_ = 0;
    double timeInFrame_ = 0.0;
};

}  // namespace lwe
