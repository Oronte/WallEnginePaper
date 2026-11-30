// @title Coucher synthwave
// @description Soleil rétro, montagnes et grille au sol qui défile ; la ville au loin est le spectre de la musique et la grille s'illumine au beat.
// @author WallEnginePaper
//
// @param color ciel      0.32 0.05 0.45 "Ciel"
// @param color grilleCol 1.00 0.20 0.80 "Grille"
// @param float vitesse   1.0  0.0 3.0   "Vitesse de la grille"
// @param float ville     1.0  0.0 2.0   "Hauteur de la ville"

float Hash(float n) { return frac(sin(n) * 43758.5453); }

float Ridge(float x, float seed)
{
    float h = 0.0;
    float amp = 0.5;
    float freq = 1.0;
    for (int i = 0; i < 4; ++i)
    {
        h += amp * abs(sin(x * freq * 3.1 + seed * 13.7 + i * 1.7));
        amp *= 0.5;
        freq *= 2.1;
    }
    return h;
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 p = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    p.x += iParallax.x * 0.03;
    float horizon = -0.02 + iParallax.y * 0.02;
    float3 col;

    if (p.y > horizon)
    {
        // Ciel : degrade et soleil a bandes.
        float h = p.y - horizon;
        col = lerp(float3(1.0, 0.35, 0.45), ciel.rgb, saturate(h * 2.2));
        col = lerp(col, float3(0.03, 0.01, 0.08), saturate(h * 1.4 - 0.3));
        float2 sp = p - float2(0.0, horizon + 0.26);
        float sunR = 0.22 * (1.0 + 0.05 * iBass);
        float sun = smoothstep(sunR, sunR - 0.004, length(sp));
        // Bandes horizontales de plus en plus larges vers le bas du soleil.
        float gap = lerp(-1.0, 0.85, saturate(-sp.y / sunR * 1.1));
        float stripe = step(gap, sin((sp.y - iTime * 0.015) * 75.0));
        float3 sunCol = lerp(float3(1.0, 0.2, 0.55), float3(1.0, 0.85, 0.25), saturate(sp.y / sunR * 0.5 + 0.5));
        col = lerp(col, sunCol, sun * stripe);
        col += sunCol * exp(-length(sp) * 4.0) * 0.25;
        // Montagnes, puis ville = spectre.
        float mountains = horizon + 0.05 + 0.12 * Ridge(p.x * 0.7 + 3.0, 1.0);
        col = lerp(col, float3(0.08, 0.02, 0.12), step(p.y, mountains) * 0.85);
        float building = floor(p.x * 40.0);
        float level = AudioSample(frac(abs(building) / 22.0)) * ville;
        float bh = horizon + 0.015 + level * 0.09 + Hash(building) * 0.015;
        float inBuilding = step(p.y, bh) * step(0.15, frac(p.x * 40.0));
        float windows = step(0.6, Hash(floor(p.x * 160.0) + floor(p.y * 220.0) * 7.0));
        col = lerp(col, float3(0.02, 0.0, 0.05) + grilleCol.rgb * windows * 0.35 * (0.3 + level), inBuilding);
    }
    else
    {
        // Sol : grille en perspective qui defile, plus vive au beat.
        float depth = 0.12 / (horizon - p.y);
        float2 g = float2(p.x * depth * 6.0, depth + iTime * vitesse * (iBpm > 0.0 ? iBpm / 120.0 : 1.0));
        float2 lines = abs(frac(g) - 0.5);
        float width = 0.02 * depth;
        float grid = smoothstep(width + 0.02, width, min(lines.x, lines.y));
        float fade = saturate(1.0 - depth * 0.08);
        col = lerp(float3(0.02, 0.0, 0.05), float3(0.08, 0.0, 0.1), fade);
        col += grilleCol.rgb * grid * fade * (0.55 + 0.9 * iBeat + 0.4 * iBass);
        // Reflet du soleil sur le sol.
        col += float3(1.0, 0.3, 0.5) * exp(-abs(p.x) * 8.0) * exp(-(horizon - p.y) * 9.0) * 0.35;
    }
    // Brume a l'horizon.
    col += float3(1.0, 0.3, 0.6) * exp(-abs(p.y - horizon) * 30.0) * 0.25;
    fragColor = float4(col, 1.0);
}
