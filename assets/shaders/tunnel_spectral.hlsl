// @title Tunnel spectral
// @description Un tunnel de néons dont les parois sont le spectre de la musique : chaque segment s'allume avec sa fréquence, la vitesse suit le tempo.
// @author WallEnginePaper
//
// @param float vitesse   1.0  0.0 3.0  "Vitesse"
// @param float rotation  0.25 -1.0 1.0 "Rotation"
// @param float saturation 0.8 0.0 1.0  "Saturation"
// @param float lignes    1.0  0.0 2.0  "Lignes de la grille"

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

    // Profondeur : 1/r ; la vitesse accelere avec le tempo quand il est connu.
    float tempo = iBpm > 0.0 ? iBpm / 120.0 : 1.0;
    float depth = 0.35 / r;
    float z = depth + iTime * vitesse * tempo * 1.2;

    float u = a / 6.2831853 + 0.5;     // autour du tunnel
    float segments = 32.0;
    float seg = floor(u * segments);
    // Spectre en miroir, calcule au centre du segment : symetrique, donc sans couture a 180 degres.
    float mirrored = abs((seg + 0.5) / segments * 2.0 - 1.0);
    // Sans musique, une vague lente parcourt les segments pour que le tunnel vive toujours.
    float idle = 0.18 + 0.14 * sin(z * 2.0 - iTime * 1.5 + mirrored * 6.0);
    float level = max(AudioSample(mirrored * 0.9), idle * saturate(1.0 - iAudioLevel * 3.0));

    // Grille : anneaux (z) et rayons (segments).
    float ring = abs(frac(z * 1.5) - 0.5);
    float ray = abs(frac(u * segments) - 0.5);
    float grid = exp(-ring * 40.0) + exp(-ray * 30.0);

    float hue = frac(mirrored * 0.6 + iTime * 0.02 + iMid * 0.1);
    float3 neon = Hsv(hue, saturation, 1.0);
    float cell = smoothstep(0.5, 0.3, ray) * smoothstep(0.5, 0.25, ring);
    float3 col = neon * cell * (0.04 + level * level * 1.6);       // segment allume par sa bande
    col += neon * grid * (0.18 + 0.45 * level) * lignes;
    col += neon * exp(-ring * 80.0) * iBeat * 0.8;                // eclair de l'anneau au beat

    // Brouillard vers le fond et lueur centrale.
    float fog = saturate(r * 2.2);
    col *= fog * fog;
    col += Hsv(frac(iTime * 0.03), 0.6, 1.0) * exp(-r * 14.0) * (0.15 + 0.6 * iBass);
    fragColor = float4(col, 1.0);
}
