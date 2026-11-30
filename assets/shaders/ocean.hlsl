// @title Océan au crépuscule
// @description Houle calme sous un ciel de fin de journée : reflets du soleil qui scintillent, écume légère, nuages lents. La souris incline doucement la vue.
// @author WallEnginePaper
//
// @param float hauteurSoleil 0.08 -0.05 0.35 "Hauteur du soleil"
// @param float houle         1.0   0.2  2.0  "Houle"
// @param float nuages        0.6   0.0  1.0  "Nuages"
// @param color teinteCiel    1.00 0.55 0.35  "Teinte du ciel"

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

float Fbm(float2 p)
{
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        v += a * Noise(p);
        p = p * 2.02 + 3.1;
        a *= 0.5;
    }
    return v;
}

float3 Sky(float3 dir, float3 sunDir)
{
    float h = saturate(dir.y);
    float3 col = lerp(teinteCiel.rgb * float3(1.0, 0.75, 0.75), float3(0.12, 0.18, 0.38), pow(h, 0.45));
    float sun = saturate(dot(dir, sunDir));
    col += float3(1.0, 0.6, 0.3) * pow(sun, 8.0) * 0.6;
    col += float3(1.0, 0.85, 0.6) * pow(sun, 900.0) * 6.0;
    // Nuages : bandes de bruit projetees sur le ciel.
    if (dir.y > 0.0)
    {
        float2 cp = dir.xz / (dir.y + 0.08) * 0.6 + float2(iTime * 0.006, 0.0);
        float c = smoothstep(0.45, 0.85, Fbm(cp * 1.6)) * nuages;
        float3 cloudCol = lerp(float3(0.35, 0.25, 0.35), float3(1.0, 0.6, 0.45), pow(sun, 3.0));
        col = lerp(col, cloudCol, c * saturate(dir.y * 8.0));
    }
    return col;
}

// Houle : somme d'ondes directionnelles ; renvoie la hauteur et sa derivee (normale analytique).
float3 Waves(float2 p, float t)
{
    float h = 0.0;
    float2 d = 0.0;
    float amp = 0.12 * houle;
    float freq = 0.6;
    float angle = 0.3;
    for (int i = 0; i < 6; ++i)
    {
        float2 dirW = float2(cos(angle), sin(angle));
        float phase = dot(p, dirW) * freq + t * sqrt(freq) * 1.4;
        h += amp * sin(phase);
        d += amp * freq * cos(phase) * dirW;
        amp *= 0.6;
        freq *= 1.75;
        angle += 1.3;
    }
    return float3(h, d);
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    float3 sunDir = normalize(float3(0.0, hauteurSoleil, 1.0));
    // Camera : legere inclinaison par la souris (parallaxe).
    float3 dir = normalize(float3(uv.x + iParallax.x * 0.05, uv.y + 0.08 + iParallax.y * 0.03, 1.4));
    float3 col;
    if (dir.y > 0.0)
    {
        col = Sky(dir, sunDir);
    }
    else
    {
        // Intersection avec le plan de la mer (camera a 2 m), puis normale de la houle.
        float dist = 2.0 / -dir.y;
        float2 p = dir.xz * dist;
        float3 w = Waves(p, iTime);
        float3 n = normalize(float3(-w.y, 1.0, -w.z));
        // Les vagues lointaines se lissent (pas de scintillement).
        n = normalize(lerp(n, float3(0, 1, 0), saturate(dist / 120.0)));
        float3 refl = reflect(dir, n);
        refl.y = abs(refl.y);
        float fresnel = 0.04 + 0.96 * pow(1.0 - saturate(dot(-dir, n)), 5.0);
        float3 water = float3(0.01, 0.05, 0.08) + float3(0.02, 0.08, 0.1) * saturate(w.x * 4.0 + 0.3);
        col = lerp(water, Sky(refl, sunDir), fresnel);
        // Scintillement du soleil sur l'eau.
        float glitter = pow(saturate(dot(refl, sunDir)), 400.0) * 8.0;
        col += float3(1.0, 0.8, 0.55) * glitter * (0.6 + 0.4 * Noise(p * 3.0 + iTime));
        // Ecume sur les cretes proches.
        col += smoothstep(0.12, 0.2, w.x) * 0.08 * saturate(1.0 - dist / 30.0);
        // Brume a l'horizon.
        col = lerp(col, Sky(normalize(float3(dir.x, 0.001, dir.z)), sunDir), saturate(dist / 260.0));
    }
    col = 1.0 - exp(-col * 1.2);
    col = pow(col, 0.95);
    fragColor = float4(col, 1.0);
}
