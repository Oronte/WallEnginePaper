// @title Pulsing nebula
// @description Slowly swirling clouds of cosmic gas; stars twinkle with the treble, colors shift with the mids and the core pulses on the beat.
// @author WallEnginePaper
//
// @param color colorA 0.10 0.25 0.85 "Cold gas"
// @param color colorB 0.95 0.30 0.55 "Hot gas"
// @param float density  1.0  0.3 2.0   "Density"
// @param float drift   0.5  0.0 2.0   "Drift"

float Hash(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float Noise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), u.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), u.x), u.y);
}

float Fbm(float2 p, int octaves)
{
    float v = 0.0;
    float a = 0.5;
    float2x2 rot = float2x2(0.8, -0.6, 0.6, 0.8);
    [unroll(5)] for (int i = 0; i < octaves; ++i)
    {
        v += a * Noise(p);
        p = mul(rot, p) * 2.03 + 11.7;
        a *= 0.5;
    }
    return v;
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    float t = iTime * 0.03 * drift;

    // Domain warping on two levels: swirls.
    float2 p = uv * 1.6 + iParallax * 0.08;
    // Warps with 4 octaves (finer detail is useless), final cloud with 5: ~25% less work.
    float2 q = float2(Fbm(p + t, 4), Fbm(p + float2(5.2, 1.3) - t, 4));
    float2 r = float2(Fbm(p + 3.0 * q + float2(1.7, 9.2) + t * 1.5, 4), Fbm(p + 3.0 * q + float2(8.3, 2.8) - t, 4));
    float gas = Fbm(p + 2.5 * r, 5);

    float hueShift = iMid * 0.25;
    float3 colA = lerp(colorA.rgb, colorB.rgb, saturate(hueShift));
    float3 colB = lerp(colorB.rgb, float3(1.0, 0.8, 0.4), saturate(length(q) - 0.4));
    float3 col = lerp(colA, colB, saturate(gas * gas * 2.0));
    col *= pow(saturate(gas * density), 1.4) * 2.6;
    col += colorA.rgb * pow(saturate(1.0 - gas), 3.0) * 0.12;  // deep blue between the clouds
    col += colB * pow(saturate(length(r) - 0.5), 3.0) * 0.6;

    // Glowing pulsing core.
    float core = exp(-length(uv - float2(0.12, 0.05)) * 3.5);
    col += colB * core * (0.25 + 0.5 * iBass + 0.7 * iBeat) * gas;

    // Stars at two depths (parallax), twinkling with the treble.
    for (int layer = 0; layer < 2; ++layer)
    {
        float2 sp = (uv + iParallax * (0.02 + layer * 0.03)) * (60.0 + layer * 70.0);
        float2 cell = floor(sp);
        float rnd = Hash(cell + layer * 31.0);
        float2 f = frac(sp) - 0.5 - (float2(Hash(cell + 3.7), Hash(cell + 9.1)) - 0.5) * 0.6;
        float star = smoothstep(0.12, 0.0, length(f)) * step(0.93, rnd);
        float twinkle = 0.5 + 0.5 * sin(iTime * (2.0 + rnd * 4.0) + rnd * 50.0);
        col += star * (0.4 + 0.6 * twinkle) * (0.6 + 1.5 * iTreble) * (layer == 0 ? 0.7 : 1.0);
    }
    col = 1.0 - exp(-col * 1.3);  // tonemapping doux
    fragColor = float4(col, 1.0);
}
