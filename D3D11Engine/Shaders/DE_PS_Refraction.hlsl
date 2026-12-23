// DE: optical camouflage. Reads HDR color and reversed depth.
#include "DE_Scene.h"

// CustomMaterials.json ps_params: displacement at rest and in motion, in px at 1080p.
cbuffer DE_RefractionParams : register(b10)
{
    float2 DE_Strength;
};

// Reverse Z: a larger sampled depth belongs to something nearer than the skin.
// Reject each bilinear tap individually, including foliage at silhouette edges.
float3 DE_BackgroundTap(int2 pixel, int2 last, float maxDepth, float3 center)
{
    pixel = clamp(pixel, int2(0, 0), last);
    return DE_SceneDepth.Load(int3(pixel, 0)) > maxDepth
        ? center : DE_SceneColor.Load(int3(pixel, 0)).rgb;
}

float4 DE_SCENE_MAIN(DE_ScenePSInput input) : SV_Target
{
    uint width, height;
    DE_SceneColor.GetDimensions(width, height);
    int2 last = int2(width, height) - 1;
    int2 centerPixel = int2(input.position.xy);
    float3 center = DE_SceneColor.Load(int3(centerPixel, 0)).rgb;

    // Project the current pose and the previous pose in the SAME camera.
    // Camera pans and TAA jitter alone must not reveal a stationary animal.
    float4 staticPrev = mul(float4(input.positionVS, 1.0), DE_ViewToPreviousClip);
    float speed = 0.0;
    if (staticPrev.w > 0.001 && input.previousClip.w > 0.001)
    {
        float2 delta = staticPrev.xy / staticPrev.w - input.previousClip.xy / input.previousClip.w;
        speed = length(delta * float2(width, height) / max(float(height), 1.0))
              * (0.5 * 1080.0) * DE_InverseDeltaSeconds;
    }

    // Geometric normals follow the deformed triangles, even on the animated tail.
    float3 face = cross(ddy(input.positionVS), ddx(input.positionVS));
    face *= rsqrt(max(dot(face, face), 1e-12));
    float3 smoothNormal = input.normalVS * rsqrt(max(dot(input.normalVS, input.normalVS), 1e-12));
    face *= dot(face, smoothNormal) < 0.0 ? -1.0 : 1.0;
    float2 bend = lerp(smoothNormal.xy, face.xy, 0.45) * float2(1.0, -1.0);

    // Strength in pixels at 1080p. A flat background remains exactly its own color.
    float strength = lerp(DE_Strength.x, DE_Strength.y, smoothstep(5.0, 110.0, speed));
    float2 samplePixel = clamp(float2(centerPixel) + bend * strength * (height / 1080.0),
                               float2(0.0, 0.0), float2(last));
    int2 p = int2(floor(samplePixel));
    float2 f = frac(samplePixel);
    float maxDepth = input.position.z + max(1e-7, input.position.z * 0.002);
    float3 top = lerp(DE_BackgroundTap(p, last, maxDepth, center),
                      DE_BackgroundTap(p + int2(1, 0), last, maxDepth, center), f.x);
    float3 bottom = lerp(DE_BackgroundTap(p + int2(0, 1), last, maxDepth, center),
                         DE_BackgroundTap(p + int2(1, 1), last, maxDepth, center), f.x);
    return float4(lerp(top, bottom, f.y), 1.0);
}
