// Effects tests: effect settings (activity, animation, JSON) and mouse interaction (ripples, trail).
#include <cstdio>
#include <string>

#include "TestUtil.h"
#include "config/AppConfig.h"
#include "effects/Interaction.h"

using lwe::test::Check;

void RunEffectsTests() {
    lwe::test::Section("Effects");
    {
        lwe::EffectSettings none;
        lwe::EffectSettings vignette;
        vignette.strength[static_cast<size_t>(lwe::EffectId::Vignette)] = 0.5f;
        lwe::EffectSettings grain;
        grain.strength[static_cast<size_t>(lwe::EffectId::Grain)] = 0.3f;
        lwe::EffectSettings snow;
        snow.overlay = lwe::OverlayType::Snow;
        lwe::EffectSettings ripples;
        ripples.ripples = true;
        Check(!none.Active() && vignette.Active() && !vignette.Animated() && grain.Animated() && snow.Animated() &&
                  ripples.Active() && !ripples.Animated(),
              "activity: nothing by default, static vignette, animated grain and particles, ripples on demand");
    }
    {
        lwe::AppConfig config;
        lwe::EffectSettings e;
        e.strength = {0.2f, 0.0f, 0.7f, 0.5f, 0.0f, 1.0f};
        e.order = {lwe::EffectId::Scanlines, lwe::EffectId::Vignette, lwe::EffectId::Bloom,
                   lwe::EffectId::Grain,     lwe::EffectId::Blur,     lwe::EffectId::Chromatic};
        e.overlay = lwe::OverlayType::Fireflies;
        e.overlayIntensity = 0.8f;
        e.ripples = true;
        e.trail = true;
        e.trailColor = {1.0f, 0.5f, 0.25f, 1.0f};
        config.effects["assets/shaders/aurora.hlsl"] = e;
        lwe::AppConfig loaded;
        std::string error;
        const bool ok = lwe::DeserializeConfig(lwe::SerializeConfig(config), loaded, error);
        Check(ok && loaded.effects.size() == 1 && loaded.effects.begin()->second == e,
              "JSON round trip of effects (strengths, order, particles, interaction)");

        const char* broken = R"({"effects": {"x": {"strength": {"vignette": 7, "grain": -1},
                                                    "order": ["vignette", "vignette", "blur"], "overlay": "volcano"}}})";
        lwe::AppConfig repaired;
        lwe::DeserializeConfig(broken, repaired, error);
        const lwe::EffectSettings& r = repaired.effects["x"];
        Check(r.Strength(lwe::EffectId::Vignette) == 1.0f && r.Strength(lwe::EffectId::Grain) == 0.0f &&
                  r.order == lwe::EffectSettings{}.order && r.overlay == lwe::OverlayType::None,
              "values clamped, incomplete or duplicated order replaced by the default order");
    }

    lwe::test::Section("Mouse interaction");
    {
        lwe::RippleSet set;
        for (int i = 0; i < 10; ++i) {
            set.Add(static_cast<float>(i), 0.0f);
            set.Advance(0.01f);
        }
        const bool capped = set.Items().size() == lwe::RippleSet::kMaxRipples && set.Items().front().x == 2.0f;
        set.Advance(lwe::RippleSet::kLifetime);
        Check(capped && set.Empty(), "ripples: 8 at most (oldest give way), gone after 1.6 s");
    }
    {
        lwe::CursorTrail trail;
        trail.Update(100.0f, 100.0f, true, 0.016f);
        trail.Update(101.0f, 100.0f, true, 0.016f);  // too close: ignored
        trail.Update(120.0f, 100.0f, true, 0.016f);
        const bool spaced = trail.Points().size() == 2 && trail.Points().front().x == 120.0f;
        for (int i = 0; i < 40; ++i) {
            trail.Update(120.0f + static_cast<float>(i) * 10.0f, 100.0f, true, 0.001f);
        }
        const bool capped = trail.Points().size() == lwe::CursorTrail::kMaxPoints;
        trail.Update(0.0f, 0.0f, false, lwe::CursorTrail::kLifetime);
        Check(spaced && capped && trail.Empty(),
              "trail: minimal spacing, 24 points at most, cleared when the cursor stops or leaves");
    }
}
