// @title Encre dans l'eau
// @description Des volutes d'encre colorée dérivent dans un courant tourbillonnant ; la souris dépose de l'encre, les beats en injectent de nouvelles couleurs. Multi-passes avec feedback.
// @author WallEnginePaper
//
// Le buffer A garde l'encre de l'image precedente (feedback) et la transporte dans un champ de vitesse
// sans divergence (rotationnel d'un bruit), puis l'image ajoute l'eclairage.
// @buffer A half
// @channel A 0 A
// @channel image 0 A
//
// @param float courant   1.0  0.0 3.0  "Force du courant"
// @param float dissipation 0.996 0.97 1.0 "Persistance de l'encre"
// @param color fond      0.93 0.92 0.88 "Fond"
// @param bool  papier    true           "Fond clair (papier)"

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

// Potentiel scalaire anime ; sa "rotation" donne un ecoulement sans source ni puits.
float Potential(float2 p)
{
    float t = iTime * 0.05;
    return Noise(p * 2.0 + float2(t, -t)) + 0.5 * Noise(p * 4.3 - float2(t * 1.7, t)) + 0.25 * Noise(p * 9.1 + t * 2.3);
}

float2 Velocity(float2 p)
{
    const float e = 0.01;
    float dx = Potential(p + float2(e, 0)) - Potential(p - float2(e, 0));
    float dy = Potential(p + float2(0, e)) - Potential(p - float2(0, e));
    return float2(dy, -dx) / (2.0 * e);
}

float3 Palette(float t)
{
    return 0.5 + 0.5 * cos(6.2831853 * (t + float3(0.0, 0.33, 0.67)));
}

void mainBufferA(out float4 fragColor, in float2 fragCoord)
{
    float2 res = iResolution.xy;
    float aspect = res.x / res.y;
    float2 uv = fragCoord / res;
    float2 p = uv * float2(aspect, 1.0);

    // Transport semi-lagrangien : on va chercher l'encre la ou elle etait il y a un instant.
    float2 vel = Velocity(p * 1.3) * 0.0016 * courant * (1.0 + iBass);
    float2 from = uv - vel / float2(aspect, 1.0);
    float4 ink = Channel0(from);
    ink.a *= dissipation;  // seule la quantite s'efface : les couleurs restent franches

    // Souris : depot continu d'une encre dont la teinte tourne avec le temps.
    float2 mouse = (iMouseNorm * 0.5 + 0.5) * float2(aspect, 1.0);
    float brush = smoothstep(0.035, 0.0, length(p - mouse)) * iMouseInside;
    ink.rgb = lerp(ink.rgb, Palette(iTime * 0.05), brush * 0.5);
    ink.a = max(ink.a, brush);

    // Beat : une goutte d'une nouvelle couleur a un endroit tire au hasard.
    float2 drop = float2(Hash(float2(iBeatCount, 2.1)) * aspect, Hash(float2(iBeatCount, 5.9)));
    float splash = smoothstep(0.07, 0.0, length(p - drop)) * step(iBeatTime, 0.05);
    ink.rgb = lerp(ink.rgb, Palette(iBeatCount * 0.17), splash);
    ink.a = max(ink.a, splash);

    // Sans musique ni souris : une source lente qui se deplace, pour que le fond vive toujours.
    float2 source = float2(0.5 * aspect + 0.35 * aspect * sin(iTime * 0.07), 0.5 + 0.3 * sin(iTime * 0.11));
    float ambient = smoothstep(0.03, 0.0, length(p - source)) * 0.08;
    ink.rgb = lerp(ink.rgb, Palette(iTime * 0.013 + 0.5), ambient);
    ink.a = max(ink.a, ambient * 4.0);

    fragColor = iFrame < 2.0 ? float4(0, 0, 0, 0) : ink;
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;
    float4 ink = Channel0(uv);
    float2 texel = 1.0 / iChannelResolution[0].xy;
    float edge = abs(Channel0(uv + float2(texel.x, 0)).a - Channel0(uv - float2(texel.x, 0)).a) +
                 abs(Channel0(uv + float2(0, texel.y)).a - Channel0(uv - float2(0, texel.y)).a);
    float amount = saturate(ink.a);
    float3 col;
    if (papier)
    {
        // Encre absorbee par un papier : couleur soustractive, bords plus sombres.
        col = lerp(fond.rgb, ink.rgb * 0.8, saturate(amount * 1.3) * 0.92);
        col *= 1.0 - saturate(edge * 4.0) * 0.25;
        col *= 0.96 + 0.04 * Noise(fragCoord * 0.35);  // grain du papier
    }
    else
    {
        // Encre lumineuse sur eau sombre.
        col = lerp(float3(0.01, 0.015, 0.03), ink.rgb, amount) + ink.rgb * saturate(edge * 3.0) * 0.5;
    }
    fragColor = float4(col, 1.0);
}
