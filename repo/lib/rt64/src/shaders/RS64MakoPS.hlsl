// RT64: MAKO single-pass sharpened cubic upscaler with anti-ringing, adapted from renut's ui_upscale_mako_ps.hlsl.
// MAKO: Copyright (C) 2025-2026 Eugenio Segala and contributors, GPL-3.0-or-later (github.com/eugeniosegala/MAKO).
#include "shared/rt64_rs64_post.h"

[[vk::push_constant]] ConstantBuffer<RS64MakoCB> gConstants : register(b0);
Texture2D<float4> gInput : register(t1);
SamplerState gSampler : register(s2);

float MakoLuma(float3 c)
{
    return dot(c, float3(0.2126, 0.7152, 0.0722));
}

// MAKO's sharpenedCubicWeights: the cubic of tension 0.8 for the four taps at -1, 0, 1, 2.
float4 MakoCubicWeights(float f)
{
    const float t = 0.8;
    const float f2 = f * f;
    const float f3 = f2 * f;
    return float4(t * (-f + 2.0 * f2 - f3),
                  1.0 + (t - 3.0) * f2 + (2.0 - t) * f3,
                  t * f + (3.0 - 2.0 * t) * f2 + (t - 2.0) * f3,
                  t * (-f2 + f3));
}

float4 PSMain(float4 position : SV_Position) : SV_Target0
{
    const float2 outputUv = (position.xy - gConstants.outputOrigin) / gConstants.outputSize;
    const float2 sourceSize = gConstants.sourceSize;
    const float2 inverseSourceSize = gConstants.invSource;
    const float2 sourcePosition = outputUv * sourceSize - 0.5;
    const float2 baseF = floor(sourcePosition);
    const int2 sourceBase = int2(baseF);
    const float2 fraction = sourcePosition - baseF;
    const float4 wx = MakoCubicWeights(fraction.x);
    const float4 wy = MakoCubicWeights(fraction.y);
    const float3 hw = float3(wx.x, wx.y + wx.z, wx.w);
    const float3 vw = float3(wy.x, wy.y + wy.z, wy.w);
    const float3 hc = (float3(baseF.x - 1.0, baseF.x + wx.z / hw.y, baseF.x + 2.0) + 0.5) * inverseSourceSize.x;
    const float3 vc = (float3(baseF.y - 1.0, baseF.y + wy.z / vw.y, baseF.y + 2.0) + 0.5) * inverseSourceSize.y;

    float4 reconstructed = gInput.SampleLevel(gSampler, float2(hc.x, vc.x), 0) * (hw.x * vw.x);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.y, vc.x), 0) * (hw.y * vw.x);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.z, vc.x), 0) * (hw.z * vw.x);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.x, vc.y), 0) * (hw.x * vw.y);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.y, vc.y), 0) * (hw.y * vw.y);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.z, vc.y), 0) * (hw.z * vw.y);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.x, vc.z), 0) * (hw.x * vw.z);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.y, vc.z), 0) * (hw.y * vw.z);
    reconstructed += gInput.SampleLevel(gSampler, float2(hc.z, vc.z), 0) * (hw.z * vw.z);

    const int2 maxCoord = int2(sourceSize) - 1;
    const int2 c0 = clamp(sourceBase, int2(0, 0), maxCoord);
    const int2 c1 = clamp(sourceBase + 1, int2(0, 0), maxCoord);
    const float4 center00 = gInput.Load(int3(c0.x, c0.y, 0));
    const float4 center10 = gInput.Load(int3(c1.x, c0.y, 0));
    const float4 center01 = gInput.Load(int3(c0.x, c1.y, 0));
    const float4 center11 = gInput.Load(int3(c1.x, c1.y, 0));
    const float4 bilinear = lerp(lerp(center00, center10, fraction.x), lerp(center01, center11, fraction.x), fraction.y);
    const float4 localMinimum = min(min(center00, center10), min(center01, center11));
    const float4 localMaximum = max(max(center00, center10), max(center01, center11));
    reconstructed = clamp(reconstructed, localMinimum, localMaximum);

    const float l00 = MakoLuma(center00.rgb);
    const float l10 = MakoLuma(center10.rgb);
    const float l01 = MakoLuma(center01.rgb);
    const float l11 = MakoLuma(center11.rgb);
    const float contrast = max(max(l00, l10), max(l01, l11)) - min(min(l00, l10), min(l01, l11));
    const float ringingRisk = smoothstep(0.06, 0.30, contrast);
    const float3 baseColor = lerp(reconstructed.rgb, bilinear.rgb, ringingRisk * 0.22);

    const float3 localAverage = 0.25 * (center00.rgb + center10.rgb + center01.rgb + center11.rgb);
    const float horizontalEdge = abs(l10 - l00) + abs(l11 - l01);
    const float verticalEdge = abs(l01 - l00) + abs(l11 - l10);
    const float edgeDirectionConfidence = abs(horizontalEdge - verticalEdge) / (horizontalEdge + verticalEdge + 0.0001);
    const float sharpeningBaseline = 3.0;
    const float sharpeningGain = sharpeningBaseline * gConstants.sharpness * lerp(0.18, 0.32, edgeDirectionConfidence) *
                                 lerp(1.0, 0.55, ringingRisk);
    float3 sharpened = baseColor + (baseColor - localAverage) * sharpeningGain;
    const float envelope = sharpeningBaseline * (0.02 + contrast * 0.08);
    sharpened = clamp(sharpened, localMinimum.rgb - envelope, localMaximum.rgb + envelope);
    return float4(max(sharpened, 0.0), saturate(reconstructed.a));
}
