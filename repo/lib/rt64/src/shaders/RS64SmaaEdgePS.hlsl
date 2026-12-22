// RT64: SMAA pass 1, luma edge detection (nearest clamp sampler). Discarded pixels keep the cleared zero target.
#include "shared/rt64_rs64_post.h"

[[vk::push_constant]] ConstantBuffer<RS64SmaaCB> gConstants : register(b0);
Texture2D<float4> gInput : register(t1);
SamplerState gSampler : register(s2);

#include "RS64SmaaCommon.hlsli"

float4 PSMain(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target0
{
    float4 offset[3];
    SMAAEdgeDetectionVS(uv, offset);
    const float2 edges = SMAALumaEdgeDetectionPS(uv, offset, gInput);
    return float4(edges, 0.0, 0.0);
}
