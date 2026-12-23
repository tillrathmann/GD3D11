// DE: optional inputs for a late DX11 material. Unused resources are stripped
// from the compiled PS, so declaring both here does not request both copies.
#ifndef DE_SCENE_H
#define DE_SCENE_H
Texture2D<float4> DE_SceneColor : register(t30);
Texture2D<float> DE_SceneDepth : register(t31); // reversed Z, near > far
cbuffer DE_SceneFrame : register(b13)
{
    float4x4 DE_ViewToPreviousClip;
    float DE_InverseDeltaSeconds;
    float DE_TimeSeconds;
    float2 DE_Padding;
};

// Define DE_SCENE_SURFACE before including this file to use the standard surface.
// Input.diffuse can carry packed VS data. Get ZenGin material alpha from DE_SurfaceColor.a.
#ifdef DE_SCENE_SURFACE
Texture2D<float4> DE_DiffuseMap : register(t0);
Texture2D<float4> DE_NormalMap  : register(t1);
Texture2D<float4> DE_FxMap      : register(t2);
SamplerState DE_SurfaceSampler  : register(s0);
cbuffer DE_Surface : register(b0)
{
    float4 DE_SurfaceColor;
};
cbuffer DE_Material : register(b2)
{
    float DE_SpecularIntensity, DE_SpecularPower, DE_NormalStrength, DE_Displacement;
    float4 DE_MaterialColor;
    float DE_Roughness;
    float3 DE_MaterialPad;
};
#endif

// Match VS_ExPacked, VS_ExInstancedObj and VS_ExSkeletal (including order).
struct DE_ScenePSInput
{
    float2 uv : TEXCOORD0;
    float2 uv2 : TEXCOORD1;
    float4 diffuse : TEXCOORD2;
    float3 normalVS : TEXCOORD4;
    float3 positionVS : TEXCOORD5;
    float4 currentClip : TEXCOORD6;
    float4 previousClip : TEXCOORD7;
    float4 tangent : TEXCOORD3;
    float4 position : SV_Position;
};

// CustomMaterials PS_Simple hook. The source is already lit and fogged.
// Return the final pixel here so that PS_Simple does not apply fog twice.
#if defined(CUSTOM_MATERIAL_SHADER) && CUSTOM_MATERIAL_SHADER
#define DE_SCENE_MAIN DE_ShadeScene
#define CUSTOM_COLOR { \
    DE_ScenePSInput de = { Input.vTexcoord, Input.vTexcoord2, Input.vDiffuse, \
        Input.vNormalVS, Input.vViewPosition, Input.vCurrClipPos, Input.vPrevClipPos, \
        Input.vTangent, Input.vPosition }; \
    return DE_ShadeScene(de); \
}
#else
#define DE_SCENE_MAIN PSMain
#endif
#endif
