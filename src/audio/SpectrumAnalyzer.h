#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "audio/BeatDetector.h"
#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

// Turns a mono audio stream into a 64-band spectrum (up to 16 kHz), normalized in decibels, with a fast
// attack and a slow release (pleasant visuals, no flicker).
// Radix-2 FFT of 2048 samples, Hann window, a new analysis every 512 samples
// (~94 analyses per second at 48 kHz).
// Layout: logarithmic above about 1 kHz; below, the FFT resolution (23.4 Hz per bin at 48 kHz) does not
// allow 34 distinct bands, so each band covers one bin (no duplicated bars).
// The bass (about 20 to 260 Hz) uses bands 0 to 9.
//
// Rhythm analysis: bass / mid / treble levels (attack and release in milliseconds), spectral flux
// (novelty) passed to BeatDetector for beats and tempo.
class SpectrumAnalyzer {
public:
    static constexpr size_t kFftSize = 2048;
    static constexpr size_t kHop = 512;

    // Frequency zone limits (Hz).
    static constexpr float kBassMaxHz = 250.0f;
    static constexpr float kMidMaxHz = 4000.0f;

    explicit SpectrumAnalyzer(uint32_t sampleRate);

    // Adds mono samples; returns true when a new analysis was produced.
    bool Push(const float* samples, size_t count);
    // No data (nothing playing) for `seconds`: the spectrum gently falls back to zero.
    void Decay(float factor, float seconds = 0.01f);

    const AudioSpectrum& Spectrum() const noexcept { return spectrum_; }
    const BeatDetector& Beats() const noexcept { return beat_; }

    // Frequency range (Hz) covered by a band.
    float BandLowFrequency(size_t band) const noexcept;
    float BandHighFrequency(size_t band) const noexcept;

    // Auto gain: a quiet source (classical music, low application volume) is raised by up to +18 dB to fill
    // the same visual range as a loud mastered track. Never attenuates; the gain is frozen during silences
    // (no burst when the sound resumes).
    void SetAutoGain(bool enabled) noexcept { autoGain_ = enabled; }
    float GainDb() const noexcept { return autoGain_ ? gainDb_ : 0.0f; }

    // Smoothing of the bass / mid / treble levels: rise and fall time constants.
    void SetSmoothing(float attackMs, float releaseMs) noexcept;
    void SetBeatSensitivity(float sensitivity) noexcept { beat_.SetSensitivity(sensitivity); }

    // Duration of one analysis (seconds): kHop / sample rate.
    float HopSeconds() const noexcept { return hopSeconds_; }

private:
    void Analyze();
    void SmoothZones(const std::array<float, 3>& target, float seconds);
    void PublishBeat();
    static void Fft(std::vector<std::complex<float>>& data, const std::vector<std::complex<float>>& twiddles);

    uint32_t sampleRate_;
    float hopSeconds_;
    std::vector<float> history_;  // ring buffer of the last kFftSize samples
    size_t writePos_ = 0;
    size_t sinceAnalysis_ = 0;
    double blockEnergy_ = 0.0;
    size_t blockCount_ = 0;

    std::vector<float> window_;
    std::vector<std::complex<float>> twiddles_;
    std::vector<std::complex<float>> work_;
    std::array<size_t, kAudioBandCount + 1> bandEdges_{};  // bin indices
    std::array<float, kAudioBandCount> bandTilt_{};       // compensation +3 dB/octave
    std::array<uint8_t, kAudioBandCount> bandZone_{};     // 0 graves, 1 mediums, 2 aigus
    AudioSpectrum spectrum_;

    // Spectral flux: previous log spectrum, zone of each bin.
    std::vector<float> previousLog_;
    std::vector<uint8_t> binZone_;
    size_t maxBin_ = 0;
    bool hasPrevious_ = false;

    float attackSeconds_ = 0.010f;
    float releaseSeconds_ = 0.200f;
    BeatDetector beat_;

    bool autoGain_ = true;
    float envelopeDb_;  // slow envelope of the RMS level (dBFS), initialized to the target
    float gainDb_ = 0.0f;
};

}  // namespace lwe
