// @title Geode
// @description Crystals cut in concentric layers like the inside of a geode: facets catching the light, glinting sparkles, slow rotation.
// @author WallEnginePaper
//
// @param color stoneColor   0.45 0.20 0.75 "Crystal color"
// @param color coreColor    0.95 0.75 0.95 "Core color"
// @param float facetSize 1.0  0.3  2.0  "Facet size"
// @param float sparkles   0.7  0.0  1.5  "Sparkles"

float2 Hash2(float2 p)
{
    p = float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)));
    return frac(sin(p) * 43758.5453);
}

// Voronoi: distance to the first and second center, cell identifier.
float3 Voronoi(float2 p, float period, out float2 cellId)
{
    float2 n = floor(p);
    float2 f = frac(p);
    float d1 = 8.0;
    float d2 = 8.0;
    cellId = 0.0;
    for (int j = -1; j <= 1; ++j)
    {
        for (int i = -1; i <= 1; ++i)
        {
            float2 g = float2(i, j);
            // Periodic cells around the circle: no seam at the 180 degree angle.
            float2 cell = float2(fmod(n.x + g.x + period, period), n.y + g.y);
            float2 o = Hash2(cell);
            o = 0.5 + 0.4 * sin(iTime * 0.12 + 6.2831 * o);
            float d = length(g + o - f);
            if (d < d1)
            {
                d2 = d1;
                d1 = d;
                cellId = cell;
            }
            else if (d < d2)
            {
                d2 = d;
            }
        }
    }
    return float3(d1, d2, d2 - d1);
}

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    float r = length(uv);
    float a = atan2(uv.y, uv.x);

    // "Radial" coordinates: the crystals line up in rings around the core.
    float layer = r * 6.0 / facetSize;
    float ring = floor(layer);
    float period = max(6.0, floor((10.0 + ring * 7.0) / facetSize));  // whole number of crystals per ring
    float2 p = float2((a / 6.2831853 + 0.5) * period, layer);
    p.y += iParallax.y * 0.2 * (1.0 + r);
    p.x = fmod(p.x + iParallax.x * 0.4 + period, period);
    float2 id;
    float3 v = Voronoi(p, period, id);

    float tone = Hash2(id).x;
    float band = frac(layer);
    // Color: from the bright core toward darker and darker crystals, agate bands.
    float3 base = lerp(coreColor.rgb, stoneColor.rgb, saturate(r * 1.8));
    base *= 0.55 + 0.45 * tone;
    base = lerp(base, base * float3(0.6, 0.5, 0.8), smoothstep(0.85, 1.0, band));
    // Facet: slope within the cell, lit by a slowly turning light.
    float2 grad = float2(sin(tone * 40.0), cos(tone * 40.0));
    float2 lightDir = float2(cos(iTime * 0.2), sin(iTime * 0.2));
    float facet = 0.5 + 0.5 * dot(grad, lightDir);
    float3 col = base * (0.35 + 0.9 * facet * (1.0 - v.x * 0.6));
    // Dark edges between the crystals, light rims.
    col *= smoothstep(0.0, 0.06, v.z);
    col += coreColor.rgb * smoothstep(0.08, 0.0, v.z) * 0.12;
    // Sparkles: a few facets catch the light and glint.
    float sparkle = pow(saturate(facet), 40.0) * step(0.7, Hash2(id + 3.1).y);
    sparkle *= 0.6 + 0.4 * sin(iTime * 3.0 + tone * 30.0);
    col += float3(1.0, 0.95, 1.0) * sparkle * sparkles * (0.8 + iTreble);
    // Glowing core and edge of the stone.
    col += coreColor.rgb * exp(-r * 7.0) * (0.35 + 0.3 * iBass);
    col *= smoothstep(1.2, 0.45, r);
    fragColor = float4(col, 1.0);
}
