// DE: a color-only example for a vertical, UV-mapped heat plume.
#include "DE_Scene.h"

float4 DE_SCENE_MAIN(DE_ScenePSInput input) : SV_Target
{
    uint w, h;
    DE_SceneColor.GetDimensions(w, h);
    float2 uv = saturate(input.uv);
    float2 edge = smoothstep(0.0, 0.23, min(uv, 1.0 - uv));
    float envelope = edge.x * edge.y;
    clip(envelope - 0.002);
    float phase = uv.y * 19.0 + DE_TimeSeconds * 3.7;
    float2 bend = float2(sin(phase + 3.0 * sin(uv.x * 7.0 + phase * 0.31)),
                         0.25 * sin(uv.x * 17.0 + phase * 1.5));
    float2 last = float2(w - 1, h - 1);
    float2 p = clamp(floor(input.position.xy) + bend * (4.0 * h / 1080.0) * envelope, 0.0, last);
    int2 a = int2(p), b = min(a + 1, int2(last));
    float2 f = frac(p);
    float3 top = lerp(DE_SceneColor.Load(int3(a, 0)).rgb, DE_SceneColor.Load(int3(b.x, a.y, 0)).rgb, f.x);
    float3 bottom = lerp(DE_SceneColor.Load(int3(a.x, b.y, 0)).rgb, DE_SceneColor.Load(int3(b, 0)).rgb, f.x);
    return float4(lerp(top, bottom, f.y), 1.0);
}
