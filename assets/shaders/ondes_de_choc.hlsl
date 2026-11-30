// @title Ondes de choc
// @description Un anneau de lumière part du centre à chaque beat ; le cœur respire avec les graves et un cercle de spectre l'entoure. Sans musique, des ondes douces continuent.
// @author WallEnginePaper
//
// @param color couleurA   0.20 0.55 1.00 "Couleur froide"
// @param color couleurB   1.00 0.28 0.62 "Couleur chaude"
// @param float vitesse    0.55 0.20 1.50 "Vitesse des ondes"
// @param float spectre    0.60 0.00 1.50 "Cercle de spectre"
// @param float etoiles    0.50 0.00 1.00 "Étoiles"

float Hash(float2 p)
{
    p = frac(p * float2(233.34, 851.73));
    p += dot(p, p + 23.45);
    return frac(p.x * p.y);
}

float3 Stars(float2 p, float t)
{
    float3 col = 0.0;
    for (int layer = 0; layer < 2; ++layer)
    {
        float scale = 28.0 + layer * 40.0;
        float2 g = p * scale + layer * 17.0;
        float2 cell = floor(g);
        float rnd = Hash(cell);
        float2 f = frac(g) - 0.5 - (float2(Hash(cell + 1.3), Hash(cell + 7.1)) - 0.5) * 0.7;
        float twinkle = 0.6 + 0.4 * sin(t * (1.0 + rnd * 3.0) + rnd * 30.0 + iTreble * 6.0);
        col += smoothstep(0.08, 0.0, length(f)) * step(0.86, rnd) * twinkle;
    }
    return col;
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 p = (fragCoord - 0.5 * iResolution.xy) / iResolution.y + iParallax * 0.04;
    float r = length(p);
    float a = atan2(p.y, p.x);

    float3 col = lerp(float3(0.008, 0.01, 0.03), float3(0.03, 0.01, 0.05), saturate(p.y + 0.5));
    col += Stars(p, iTime) * etoiles * 0.6;

    // Anneaux : avec de la musique, un par beat (les plus anciens suivent la periode) ; sinon un rythme lent.
    bool music = iBeatTime < 3.0;
    float period = iBpm > 0.0 ? 60.0 / iBpm : 0.55;
    for (int i = 0; i < 6; ++i)
    {
        float age = music ? iBeatTime + i * period : frac(iTime * 0.18 + i / 6.0) * 5.0;
        float radius = age * vitesse;
        float fade = exp(-age * (music ? 1.1 : 0.7)) * (music ? 1.0 : 0.45);
        float wobble = 0.012 * sin(a * 7.0 + age * 5.0 + i * 2.0);
        float width = 0.006 + age * 0.012;
        float d = (r - radius + wobble) / width;
        float ring = exp(-d * d);
        float seed = music ? iBeatCount - i : floor(iTime * 0.18 + i / 6.0) * 6.0 + i;
        float3 tint = lerp(couleurA.rgb, couleurB.rgb, frac(seed * 0.37 + 0.2));
        col += tint * ring * fade * 1.4;
        col += tint * exp(-abs(r - radius) * 18.0) * fade * 0.12;  // halo de l'anneau
    }

    // Coeur : respire avec les graves, eclat au beat.
    float core = exp(-r * (9.0 - 4.0 * iBass)) * (0.35 + 0.9 * iBass + 0.8 * iBeat);
    col += lerp(couleurA.rgb, couleurB.rgb, 0.5 + 0.5 * sin(iTime * 0.2)) * core;

    // Cercle de spectre : 64 bandes en miroir autour du coeur.
    float u = abs(a) / 3.14159265;
    float band = AudioSample(u * 0.85);
    float target = 0.2 + band * 0.12 * spectre;
    float circle = exp(-pow((r - target) * 220.0, 2.0)) + exp(-abs(r - target) * 60.0) * 0.15;
    col += lerp(couleurA.rgb, couleurB.rgb, u) * circle * spectre * (0.4 + band);

    // Vignettage et leger grain.
    col *= smoothstep(1.25, 0.25, r);
    col += (Hash(fragCoord + frac(iTime) * 100.0) - 0.5) * 0.015;
    fragColor = float4(col, 1.0);
}
