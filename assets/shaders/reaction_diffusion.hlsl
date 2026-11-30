// @title Réaction-diffusion
// @description Motifs vivants de Gray-Scott (coraux, labyrinthes, cellules) qui poussent en continu ; la souris et chaque beat ensemencent de nouvelles taches. Multi-passes.
// @author WallEnginePaper
//
// Deux buffers a mi-resolution se repondent (A lit B, B lit A) : deux pas de simulation par image.
// @buffer A half
// @buffer B half
// @channel A 0 B
// @channel B 0 A
// @channel image 0 A
//
// @param float alimentation 0.037 0.010 0.080 "Alimentation (f)"
// @param float elimination  0.060 0.040 0.070 "Élimination (k)"
// @param color couleurA     0.05 0.10 0.25    "Fond"
// @param color couleurB     0.20 0.85 0.90    "Motif"
// @param float relief       1.0  0.0  2.0     "Relief"

float Hash(float2 p)
{
    p = frac(p * float2(443.897, 441.423));
    p += dot(p, p + 19.19);
    return frac(p.x * p.y);
}

// Un pas de Gray-Scott : x = U (substrat), y = V (catalyseur).
float4 Step(float2 fragCoord)
{
    float2 texel = 1.0 / iResolution.xy;
    float2 uv = fragCoord * texel;
    float2 c = Channel0(uv).xy;
    if (iFrame < 2.0)
    {
        // Etat initial : U = 1 partout, quelques graines de V.
        float seed = step(0.985, Hash(floor(fragCoord / 6.0)));
        return float4(1.0, seed, 0.0, 1.0);
    }
    // Laplacien 3x3 (poids 0,2 sur les cotes, 0,05 dans les coins).
    float2 lap = -c;
    lap += 0.2 * (Channel0(uv + float2(texel.x, 0)).xy + Channel0(uv - float2(texel.x, 0)).xy +
                  Channel0(uv + float2(0, texel.y)).xy + Channel0(uv - float2(0, texel.y)).xy);
    lap += 0.05 * (Channel0(uv + texel).xy + Channel0(uv - texel).xy +
                   Channel0(uv + float2(texel.x, -texel.y)).xy + Channel0(uv + float2(-texel.x, texel.y)).xy);
    float u = c.x;
    float v = c.y;
    float uvv = u * v * v;
    float du = 1.0 * lap.x - uvv + alimentation * (1.0 - u);
    float dv = 0.5 * lap.y + uvv - (alimentation + elimination) * v;
    float2 next = saturate(float2(u + du, v + dv));

    // Ensemencement : la souris, et une tache a chaque beat (position tiree du numero du beat).
    float2 p = uv * float2(iResolution.x / iResolution.y, 1.0);
    float2 mouse = (iMouseNorm * 0.5 + 0.5) * float2(iResolution.x / iResolution.y, 1.0);
    next.y = max(next.y, smoothstep(0.03, 0.0, length(p - mouse)) * iMouseInside * 0.8);
    float2 beatPos = float2(Hash(float2(iBeatCount, 1.7)), Hash(float2(iBeatCount, 8.3))) * float2(iResolution.x / iResolution.y, 1.0);
    next.y = max(next.y, smoothstep(0.035, 0.0, length(p - beatPos)) * step(iBeatTime, 0.05) * 0.9);
    return float4(next, 0.0, 1.0);
}

void mainBufferA(out float4 fragColor, in float2 fragCoord) { fragColor = Step(fragCoord); }
void mainBufferB(out float4 fragColor, in float2 fragCoord) { fragColor = Step(fragCoord); }

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;
    float2 texel = 1.0 / iChannelResolution[0].xy;
    float v = Channel0(uv).y;
    // Relief : normale tiree du gradient de V, eclairage rasant.
    float dx = Channel0(uv + float2(texel.x, 0)).y - Channel0(uv - float2(texel.x, 0)).y;
    float dy = Channel0(uv + float2(0, texel.y)).y - Channel0(uv - float2(0, texel.y)).y;
    float3 n = normalize(float3(-dx * 6.0 * relief, -dy * 6.0 * relief, 1.0));
    float light = saturate(dot(n, normalize(float3(-0.4, 0.6, 0.7))));
    float shape = smoothstep(0.12, 0.35, v);
    float3 col = lerp(couleurA.rgb, couleurB.rgb, shape);
    col *= 0.55 + 0.6 * light;
    col += pow(saturate(dot(reflect(-normalize(float3(-0.4, 0.6, 0.7)), n), float3(0, 0, 1))), 24.0) * 0.35 * shape;
    col *= 0.85 + 0.3 * iBass * shape;
    fragColor = float4(col, 1.0);
}
