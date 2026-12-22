// RT64: AMD FidelityFX Super Resolution 1 RCAS (robust contrast-adaptive sharpening), adapted from renut's fsr_rcas_ps.hlsl.
// ffx/ffx_fsr1.h and ffx/ffx_a.h are AMD's (MIT: ffx/LICENSE.txt).
#include "shared/rt64_rs64_post.h"

[[vk::push_constant]] ConstantBuffer<RS64FsrRcasCB> gConstants : register(b0);
Texture2D<float4> gInput : register(t1);
SamplerState gSampler : register(s2);

#define A_GPU 1
#define A_HLSL 1
#include "ffx/ffx_a.h"

#define FSR_RCAS_F 1
AF4 FsrRcasLoadF(ASU2 p) { return gInput.Load(int3(p, 0)); }
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}
#include "ffx/ffx_fsr1.h"

// AMD's FsrRcasF (FSR_RCAS_PASSTHROUGH_ALPHA, no denoise), with the flat test after the loads.
float4 FsrRcasFlatF(AU2 ip, AF1 sharpness, AF1 flat)
{
    ASU2 sp = ASU2(ip);
    AF3 b = FsrRcasLoadF(sp + ASU2(0, -1)).rgb;
    AF3 d = FsrRcasLoadF(sp + ASU2(-1, 0)).rgb;
    AF4 ee = FsrRcasLoadF(sp);
    AF3 e = ee.rgb;
    AF3 f = FsrRcasLoadF(sp + ASU2(1, 0)).rgb;
    AF3 h = FsrRcasLoadF(sp + ASU2(0, 1)).rgb;
    const AF1 gMax = max(max(max(b.g, d.g), max(f.g, h.g)), e.g);
    const AF1 gMin = min(min(min(b.g, d.g), min(f.g, h.g)), e.g);
    [branch] if (gMax - gMin < flat)
        return ee;
    // From here AMD's FsrRcasF as it is.
    AF1 bR = b.r, bG = b.g, bB = b.b;
    AF1 dR = d.r, dG = d.g, dB = d.b;
    AF1 eR = e.r, eG = e.g, eB = e.b;
    AF1 fR = f.r, fG = f.g, fB = f.b;
    AF1 hR = h.r, hG = h.g, hB = h.b;
    AF1 mn4R = min(AMin3F1(bR, dR, fR), hR);
    AF1 mn4G = min(AMin3F1(bG, dG, fG), hG);
    AF1 mn4B = min(AMin3F1(bB, dB, fB), hB);
    AF1 mx4R = max(AMax3F1(bR, dR, fR), hR);
    AF1 mx4G = max(AMax3F1(bG, dG, fG), hG);
    AF1 mx4B = max(AMax3F1(bB, dB, fB), hB);
    AF2 peakC = AF2(1.0, -1.0 * 4.0);
    AF1 hitMinR = min(mn4R, eR) * ARcpF1(AF1_(4.0) * mx4R);
    AF1 hitMinG = min(mn4G, eG) * ARcpF1(AF1_(4.0) * mx4G);
    AF1 hitMinB = min(mn4B, eB) * ARcpF1(AF1_(4.0) * mx4B);
    AF1 hitMaxR = (peakC.x - max(mx4R, eR)) * ARcpF1(AF1_(4.0) * mn4R + peakC.y);
    AF1 hitMaxG = (peakC.x - max(mx4G, eG)) * ARcpF1(AF1_(4.0) * mn4G + peakC.y);
    AF1 hitMaxB = (peakC.x - max(mx4B, eB)) * ARcpF1(AF1_(4.0) * mn4B + peakC.y);
    AF1 lobeR = max(-hitMinR, hitMaxR);
    AF1 lobeG = max(-hitMinG, hitMaxG);
    AF1 lobeB = max(-hitMinB, hitMaxB);
    AF1 lobe = max(AF1_(-FSR_RCAS_LIMIT), min(AMax3F1(lobeR, lobeG, lobeB), AF1_(0.0))) * sharpness;
    AF1 rcpL = APrxMedRcpF1(AF1_(4.0) * lobe + AF1_(1.0));
    return float4((lobe * bR + lobe * dR + lobe * hR + lobe * fR + eR) * rcpL,
                  (lobe * bG + lobe * dG + lobe * hG + lobe * fG + eG) * rcpL,
                  (lobe * bB + lobe * dB + lobe * hB + lobe * fB + eB) * rcpL, ee.a);
}

float4 PSMain(float4 position : SV_Position) : SV_Target0
{
    return FsrRcasFlatF(AU2(position.xy), gConstants.sharpness, gConstants.flatThreshold);
}
