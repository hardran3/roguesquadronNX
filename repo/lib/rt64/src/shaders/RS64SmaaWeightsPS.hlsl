// RT64: SMAA pass 2, blending weights from the edges, area and search textures (linear clamp sampler).
#include "shared/rt64_rs64_post.h"

[[vk::push_constant]] ConstantBuffer<RS64SmaaCB> gConstants : register(b0);
Texture2D<float4> gInput : register(t1);
Texture2D<float4> gAux : register(t2);
Texture2D<float4> gExtra : register(t3);
SamplerState gSampler : register(s4);

#include "RS64SmaaCommon.hlsli"

float4 PSMain(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target0
{
    float2 pixcoord;
    float4 offset[3];
    SMAABlendingWeightCalculationVS(uv, pixcoord, offset);
    return SMAABlendingWeightCalculationPS(uv, pixcoord, offset, gInput, gAux, gExtra, float4(0.0, 0.0, 0.0, 0.0));
}
