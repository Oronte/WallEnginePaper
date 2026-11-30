#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lwe {

// Beat detection and tempo estimation from a "novelty" function (spectral flux) fed at a fixed rate
// (one value per FFT analysis, ~94 per second). Pure logic, no Win32: tested by ctest on synthetic
// signals.
//
// - Onset: local peak of the novelty above an adaptive threshold (mean + k * standard deviation over ~1.5 s),
//   with a minimal gap between two beats. Decided one analysis late (~11 ms).
// - Tempo: autocorrelation of the novelty over ~6 s, recomputed twice per second, weighted toward 120 BPM
//   (avoids octave errors), refined by parabolic interpolation, then smoothed.
// - Intensity: 1 on the beat, exponential decay (a quarter period when the tempo is known).
class BeatDetector {
public:
    explicit BeatDetector(float frameRate);

    // 0.25 (few beats, only the clearest) to 2 (very sensitive); 1 by default.
    void SetSensitivity(float sensitivity) noexcept;

    // One novelty value (>= 0) per analysis. Returns true when a beat was just detected.
    bool Process(float novelty);
    // Time elapsed without analysis (nothing playing): the intensity falls, the tempo is eventually forgotten.
    void Advance(float seconds);

    float Bpm() const noexcept { return bpm_; }          // 0 = inconnu
    float Confidence() const noexcept { return confidence_; }
    float Intensity() const noexcept { return intensity_; }
    float SecondsSinceBeat() const noexcept { return sinceBeat_; }
    uint32_t BeatCount() const noexcept { return beatCount_; }
    // Last novelty received and current threshold (diagnostics, meter).
    float LastNovelty() const noexcept { return filled_ ? History(0) : 0.0f; }
    float Threshold() const noexcept { return threshold_; }

    static constexpr float kMinBpm = 60.0f;
    static constexpr float kMaxBpm = 200.0f;

private:
    void EstimateTempo();
    void UpdateIntensity();
    float History(size_t ago) const noexcept;  // 0 = most recent value

    float frameRate_;
    float frameSeconds_;
    float sensitivity_ = 1.0f;

    std::vector<float> history_;  // ring buffer of the novelty (~6 s)
    size_t writePos_ = 0;
    size_t filled_ = 0;
    size_t sinceTempo_ = 0;

    size_t thresholdWindow_;  // adaptive threshold window (analyses)

    float threshold_ = 0.0f;
    float peakEnvelope_ = 0.0f;  // recent maximum of the novelty, slow decay
    float sinceBeat_ = 1e6f;
    float intensity_ = 0.0f;
    uint32_t beatCount_ = 0;

    float bpm_ = 0.0f;
    float confidence_ = 0.0f;
    float candidateBpm_ = 0.0f;  // new tempo waiting for confirmation
    std::vector<float> autocorrelation_;
};

}  // namespace lwe
