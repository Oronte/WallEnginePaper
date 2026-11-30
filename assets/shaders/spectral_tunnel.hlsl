// @title Spectral tunnel
// @description A neon tunnel whose walls are the music spectrum: each segment lights up with its frequency, the speed follows the tempo.
// @author WallEnginePaper
//
// @param float tunnelSpeed   1.0  0.0 3.0  "Speed"
// @param float rotation  0.25 -1.0 1.0 "Rotation"
// @param float saturation 0.8 0.0 1.0  "Saturation"
// @param float gridLines    1.0  0.0 2.0  "Grid lines"

float3 Hsv(float h, float s, float v)
{
    float3 p = abs(frac(h + float3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return v * lerp(float3(1.0, 1.0, 1.0), saturate(p - 1.0), s);
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 p = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    p += iParallax * 0.06;
    float r = max(length(p), 0.0001);
    float a = atan2(p.y, p.x) + iTime * rotation * 0.3;

    // Depth: 1/r; the speed rises with the tempo when it is known.
    float tempo = iBpm > 0.0 ? iBpm / 120.0 : 1.0;
    float depth = 0.35 / r;
    float z = depth + iTime * tunnelSpeed * tempo * 1.2;

    float u = a / 6.2831853 + 0.5;     // around the tunnel
    float segments = 32.0;
    float seg = floor(u * segments);
    // Mirrored spectrum, computed at the segment center: symmetric, so no seam at 180 degrees.
    float mirrored = abs((seg + 0.5) / segments * 2.0 - 1.0);
    // Without music, a slow wave runs through the segments so that the tunnel always lives.
    float idle = 0.18 + 0.14 * sin(z * 2.0 - iTime * 1.5 + mirrored * 6.0);
    float level = max(AudioSample(mirrored * 0.9), idle * saturate(1.0 - iAudioLevel * 3.0));

    // Grid: rings (z) and spokes (segments).
    float ring = abs(frac(z * 1.5) - 0.5);
    float ray = abs(frac(u * segments) - 0.5);
    float grid = exp(-ring * 40.0) + exp(-ray * 30.0);

    float hue = frac(mirrored * 0.6 + iTime * 0.02 + iMid * 0.1);
    float3 neon = Hsv(hue, saturation, 1.0);
    float cell = smoothstep(0.5, 0.3, ray) * smoothstep(0.5, 0.25, ring);
    float3 col = neon * cell * (0.04 + level * level * 1.6);       // segment lit by its band
    col += neon * grid * (0.18 + 0.45 * level) * gridLines;
    col += neon * exp(-ring * 80.0) * iBeat * 0.8;                // ring flash on the beat

    // Fog toward the back and central glow.
    float fog = saturate(r * 2.2);
    col *= fog * fog;
    col += Hsv(frac(iTime * 0.03), 0.6, 1.0) * exp(-r * 14.0) * (0.15 + 0.6 * iBass);
    fragColor = float4(col, 1.0);
}
