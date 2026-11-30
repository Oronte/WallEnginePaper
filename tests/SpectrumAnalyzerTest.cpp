// SpectrumAnalyzer tests: pure sine waves must light the right band, silence none.
// Run by `ctest` (WallEnginePaperTests target).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <vector>

#include "TestUtil.h"
#include "audio/SpectrumAnalyzer.h"

namespace {

using lwe::test::Check;

constexpr uint32_t kRate = 48000;

std::vector<float> Sine(float frequency, float amplitude, size_t count) {
    std::vector<float> samples(count);
    for (size_t i = 0; i < count; ++i) {
        samples[i] = amplitude * std::sin(2.0f * std::numbers::pi_v<float> * frequency * static_cast<float>(i) / kRate);
    }
    return samples;
}

size_t PeakBand(const lwe::AudioSpectrum& spectrum) {
    return static_cast<size_t>(std::max_element(spectrum.bands.begin(), spectrum.bands.end()) - spectrum.bands.begin());
}

// Expected band for a frequency (same logarithmic layout as the analyzer: 40 Hz -> 16 kHz).
size_t ExpectedBand(float frequency) {
    const float t = std::log(frequency / 40.0f) / std::log(16000.0f / 40.0f);
    return static_cast<size_t>(std::clamp(t * 64.0f, 0.0f, 63.0f));
}

}  // namespace

void RunSpectrumAnalyzerTests() {
    lwe::test::Section("SpectrumAnalyzer");
    {
        lwe::SpectrumAnalyzer analyzer(kRate);
        const auto silence = std::vector<float>(kRate, 0.0f);
        analyzer.Push(silence.data(), silence.size());
        const auto& s = analyzer.Spectrum();
        Check(*std::max_element(s.bands.begin(), s.bands.end()) == 0.0f && s.level == 0.0f, "silence: empty spectrum");
    }

    for (const float frequency : {100.0f, 440.0f, 1000.0f, 5000.0f, 12000.0f}) {
        lwe::SpectrumAnalyzer analyzer(kRate);
        const auto tone = Sine(frequency, 0.5f, kRate / 2);
        analyzer.Push(tone.data(), tone.size());
        const auto& s = analyzer.Spectrum();
        const size_t peak = PeakBand(s);
        const size_t expected = ExpectedBand(frequency);
        // The tone must fall within the strongest band (give or take one bin: window leakage).
        const float binWidth = static_cast<float>(kRate) / lwe::SpectrumAnalyzer::kFftSize;
        const float low = analyzer.BandLowFrequency(peak) - binWidth;
        const float high = analyzer.BandHighFrequency(peak) + binWidth;
        char label[200];
        std::snprintf(label, sizeof(label), "%.0f Hz: peak in band %zu [%.0f-%.0f Hz], value %.2f, level %.2f",
                      frequency, peak, analyzer.BandLowFrequency(peak), analyzer.BandHighFrequency(peak),
                      s.bands[peak], s.level);
        Check(frequency >= low && frequency <= high && s.bands[peak] > 0.6f && s.level > 0.5f, label);

        // A band far from the tone must stay clearly lower (no massive spectral leakage).
        const size_t distant = expected > 32 ? expected - 24 : expected + 24;
        std::snprintf(label, sizeof(label), "%.0f Hz: distant band %zu low (%.2f)", frequency, distant, s.bands[distant]);
        Check(s.bands[distant] < s.bands[peak] * 0.5f, label);
    }

    {
        lwe::SpectrumAnalyzer analyzer(kRate);
        const auto tone = Sine(440.0f, 0.5f, kRate / 2);
        analyzer.Push(tone.data(), tone.size());
        const float before = analyzer.Spectrum().bands[PeakBand(analyzer.Spectrum())];
        for (int i = 0; i < 50; ++i) {
            analyzer.Decay(0.88f);
        }
        const float after = *std::max_element(analyzer.Spectrum().bands.begin(), analyzer.Spectrum().bands.end());
        Check(after < before * 0.01f, "falls back to zero once the sound stops");
    }

    {
        // A loud sound must give a higher level than a quiet one (auto gain off).
        lwe::SpectrumAnalyzer loud(kRate);
        lwe::SpectrumAnalyzer quiet(kRate);
        loud.SetAutoGain(false);
        quiet.SetAutoGain(false);
        const auto loudTone = Sine(1000.0f, 0.8f, kRate / 2);
        const auto quietTone = Sine(1000.0f, 0.02f, kRate / 2);
        loud.Push(loudTone.data(), loudTone.size());
        quiet.Push(quietTone.data(), quietTone.size());
        Check(loud.Spectrum().level > quiet.Spectrum().level + 0.2f, "level proportional to the volume");
    }

    {
        // Auto gain: a quiet source (-36 dBFS) is raised, a loud sound is left alone,
        // silence stays at zero.
        lwe::SpectrumAnalyzer withGain(kRate);
        lwe::SpectrumAnalyzer without(kRate);
        without.SetAutoGain(false);
        const auto quietTone = Sine(440.0f, 0.016f, kRate * 15);
        withGain.Push(quietTone.data(), quietTone.size());
        without.Push(quietTone.data(), quietTone.size());
        const float boosted = withGain.Spectrum().bands[PeakBand(withGain.Spectrum())];
        const float raw = without.Spectrum().bands[PeakBand(without.Spectrum())];
        char label[160];
        std::snprintf(label, sizeof(label), "auto gain: quiet source raised (%.2f -> %.2f, %+.1f dB)", raw, boosted,
                      withGain.GainDb());
        Check(boosted > raw + 0.2f && withGain.GainDb() > 15.0f, label);

        lwe::SpectrumAnalyzer loud(kRate);
        const auto loudTone = Sine(440.0f, 0.5f, kRate * 5);
        loud.Push(loudTone.data(), loudTone.size());
        Check(loud.GainDb() == 0.0f, "auto gain: no gain on a loud sound");

        const auto silence = std::vector<float>(kRate * 5, 0.0f);
        withGain.Push(silence.data(), silence.size());
        for (int i = 0; i < 100; ++i) {
            withGain.Decay(0.88f);
        }
        Check(withGain.Spectrum().level < 0.01f && withGain.GainDb() > 15.0f, "auto gain: frozen and without effect in silence");
    }

    {
        // Frequency zones: each tone lights its own zone, not the others.
        struct Case {
            float frequency;
            int zone;
        };
        for (const Case c : {Case{100.0f, 0}, Case{1000.0f, 1}, Case{8000.0f, 2}}) {
            lwe::SpectrumAnalyzer analyzer(kRate);
            const auto tone = Sine(c.frequency, 0.3f, kRate);
            analyzer.Push(tone.data(), tone.size());
            const auto& s = analyzer.Spectrum();
            const float zones[3] = {s.bass, s.mid, s.treble};
            const float others = std::max(zones[(c.zone + 1) % 3], zones[(c.zone + 2) % 3]);
            char label[160];
            std::snprintf(label, sizeof(label), "zones: %.0f Hz -> bass %.2f, mids %.2f, treble %.2f", c.frequency,
                          s.bass, s.mid, s.treble);
            Check(zones[c.zone] > 0.4f && others < zones[c.zone] * 0.35f, label);
        }
    }

    {
        // Attack / release: with a long release, the bass falls more slowly.
        lwe::SpectrumAnalyzer fast(kRate);
        lwe::SpectrumAnalyzer slow(kRate);
        fast.SetSmoothing(5.0f, 50.0f);
        slow.SetSmoothing(5.0f, 800.0f);
        const auto tone = Sine(80.0f, 0.4f, kRate / 2);
        fast.Push(tone.data(), tone.size());
        slow.Push(tone.data(), tone.size());
        const auto silence = std::vector<float>(kRate / 5, 0.0f);
        fast.Push(silence.data(), silence.size());
        slow.Push(silence.data(), silence.size());
        char label[160];
        std::snprintf(label, sizeof(label), "adjustable release: bass after 200 ms of silence %.2f (50 ms) < %.2f (800 ms)",
                      fast.Spectrum().bass, slow.Spectrum().bass);
        Check(fast.Spectrum().bass < 0.1f && slow.Spectrum().bass > 0.3f, label);
    }
}
