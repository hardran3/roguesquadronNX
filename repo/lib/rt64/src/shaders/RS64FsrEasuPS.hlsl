// RT64: AMD FidelityFX Super Resolution 1 EASU (edge-adaptive spatial upsampling), adapted from renut's fsr_easu_ps.hlsl.
// ffx/ffx_fsr1.h and ffx/ffx_a.h are AMD's (MIT: ffx/LICENSE.txt).
#include "shared/rt64_rs64_post.h"

[[vk::push_constant]] ConstantBuffer<RS64FsrEasuCB> gConstants : register(b0);
Texture2D<float4> gInput : register(t1);
SamplerState gSampler : register(s2);

#define A_GPU 1
#define A_HLSL 1
#include "ffx/ffx_a.h"

#define FSR_EASU_F 1
AF4 FsrEasuRF(AF2 p) { return gInput.GatherRed(gSampler, p); }
AF4 FsrEasuGF(AF2 p) { return gInput.GatherGreen(gSampler, p); }
AF4 FsrEasuBF(AF2 p) { return gInput.GatherBlue(gSampler, p); }
#include "ffx/ffx_fsr1.h"

// AMD's FsrEasuF (ffx_fsr1.h, MIT), with the flat test after the green gathers. Returns false for a flat pixel (pix
// not set: the caller samples bilinearly).
bool FsrEasuFlatF(out AF3 pix, AU2 ip, AU4 con0, AU4 con1, AU4 con2, AU4 con3, AF1 flat)
{
    pix = AF3_(0.0);
    AF2 pp = AF2(ip) * AF2_AU2(con0.xy) + AF2_AU2(con0.zw);
    AF2 fp = floor(pp);
    pp -= fp;
    AF2 p0 = fp * AF2_AU2(con1.xy) + AF2_AU2(con1.zw);
    AF2 p1 = p0 + AF2_AU2(con2.xy);
    AF2 p2 = p0 + AF2_AU2(con2.zw);
    AF2 p3 = p0 + AF2_AU2(con3.xy);
    AF4 bczzG = FsrEasuGF(p0);
    AF4 ijfeG = FsrEasuGF(p1);
    AF4 klhgG = FsrEasuGF(p2);
    AF4 zzonG = FsrEasuGF(p3);
    // The 12 taps' green (bczz's z and w and zzon's x and y are outside the kernel).
    const AF1 gMax = max(max(max(max(bczzG.x, bczzG.y), max(zzonG.z, zzonG.w)), max(ijfeG.x, ijfeG.y)),
                         max(max(ijfeG.z, ijfeG.w), max(max(klhgG.x, klhgG.y), max(klhgG.z, klhgG.w))));
    const AF1 gMin = min(min(min(min(bczzG.x, bczzG.y), min(zzonG.z, zzonG.w)), min(ijfeG.x, ijfeG.y)),
                         min(min(ijfeG.z, ijfeG.w), min(min(klhgG.x, klhgG.y), min(klhgG.z, klhgG.w))));
    [branch] if (gMax - gMin < flat)
        return false;
    AF4 bczzR = FsrEasuRF(p0);
    AF4 bczzB = FsrEasuBF(p0);
    AF4 ijfeR = FsrEasuRF(p1);
    AF4 ijfeB = FsrEasuBF(p1);
    AF4 klhgR = FsrEasuRF(p2);
    AF4 klhgB = FsrEasuBF(p2);
    AF4 zzonR = FsrEasuRF(p3);
    AF4 zzonB = FsrEasuBF(p3);
    // From here AMD's FsrEasuF as it is.
    AF4 bczzL = bczzB * AF4_(0.5) + (bczzR * AF4_(0.5) + bczzG);
    AF4 ijfeL = ijfeB * AF4_(0.5) + (ijfeR * AF4_(0.5) + ijfeG);
    AF4 klhgL = klhgB * AF4_(0.5) + (klhgR * AF4_(0.5) + klhgG);
    AF4 zzonL = zzonB * AF4_(0.5) + (zzonR * AF4_(0.5) + zzonG);
    AF1 bL = bczzL.x;
    AF1 cL = bczzL.y;
    AF1 iL = ijfeL.x;
    AF1 jL = ijfeL.y;
    AF1 fL = ijfeL.z;
    AF1 eL = ijfeL.w;
    AF1 kL = klhgL.x;
    AF1 lL = klhgL.y;
    AF1 hL = klhgL.z;
    AF1 gL = klhgL.w;
    AF1 oL = zzonL.z;
    AF1 nL = zzonL.w;
    AF2 dir = AF2_(0.0);
    AF1 len = AF1_(0.0);
    FsrEasuSetF(dir, len, pp, true, false, false, false, bL, eL, fL, gL, jL);
    FsrEasuSetF(dir, len, pp, false, true, false, false, cL, fL, gL, hL, kL);
    FsrEasuSetF(dir, len, pp, false, false, true, false, fL, iL, jL, kL, nL);
    FsrEasuSetF(dir, len, pp, false, false, false, true, gL, jL, kL, lL, oL);
    AF2 dir2 = dir * dir;
    AF1 dirR = dir2.x + dir2.y;
    AP1 zro = dirR < AF1_(1.0 / 32768.0);
    dirR = APrxLoRsqF1(dirR);
    dirR = zro ? AF1_(1.0) : dirR;
    dir.x = zro ? AF1_(1.0) : dir.x;
    dir *= AF2_(dirR);
    len = len * AF1_(0.5);
    len *= len;
    AF1 stretch = (dir.x * dir.x + dir.y * dir.y) * APrxLoRcpF1(max(abs(dir.x), abs(dir.y)));
    AF2 len2 = AF2(AF1_(1.0) + (stretch - AF1_(1.0)) * len, AF1_(1.0) + AF1_(-0.5) * len);
    AF1 lob = AF1_(0.5) + AF1_((1.0 / 4.0 - 0.04) - 0.5) * len;
    AF1 clp = APrxLoRcpF1(lob);
    AF3 min4 = min(AMin3F3(AF3(ijfeR.z, ijfeG.z, ijfeB.z), AF3(klhgR.w, klhgG.w, klhgB.w), AF3(ijfeR.y, ijfeG.y, ijfeB.y)),
                   AF3(klhgR.x, klhgG.x, klhgB.x));
    AF3 max4 = max(AMax3F3(AF3(ijfeR.z, ijfeG.z, ijfeB.z), AF3(klhgR.w, klhgG.w, klhgB.w), AF3(ijfeR.y, ijfeG.y, ijfeB.y)),
                   AF3(klhgR.x, klhgG.x, klhgB.x));
    AF3 aC = AF3_(0.0);
    AF1 aW = AF1_(0.0);
    FsrEasuTapF(aC, aW, AF2(0.0, -1.0) - pp, dir, len2, lob, clp, AF3(bczzR.x, bczzG.x, bczzB.x));  // b
    FsrEasuTapF(aC, aW, AF2(1.0, -1.0) - pp, dir, len2, lob, clp, AF3(bczzR.y, bczzG.y, bczzB.y));  // c
    FsrEasuTapF(aC, aW, AF2(-1.0, 1.0) - pp, dir, len2, lob, clp, AF3(ijfeR.x, ijfeG.x, ijfeB.x));  // i
    FsrEasuTapF(aC, aW, AF2(0.0, 1.0) - pp, dir, len2, lob, clp, AF3(ijfeR.y, ijfeG.y, ijfeB.y));   // j
    FsrEasuTapF(aC, aW, AF2(0.0, 0.0) - pp, dir, len2, lob, clp, AF3(ijfeR.z, ijfeG.z, ijfeB.z));   // f
    FsrEasuTapF(aC, aW, AF2(-1.0, 0.0) - pp, dir, len2, lob, clp, AF3(ijfeR.w, ijfeG.w, ijfeB.w));  // e
    FsrEasuTapF(aC, aW, AF2(1.0, 1.0) - pp, dir, len2, lob, clp, AF3(klhgR.x, klhgG.x, klhgB.x));   // k
    FsrEasuTapF(aC, aW, AF2(2.0, 1.0) - pp, dir, len2, lob, clp, AF3(klhgR.y, klhgG.y, klhgB.y));   // l
    FsrEasuTapF(aC, aW, AF2(2.0, 0.0) - pp, dir, len2, lob, clp, AF3(klhgR.z, klhgG.z, klhgB.z));   // h
    FsrEasuTapF(aC, aW, AF2(1.0, 0.0) - pp, dir, len2, lob, clp, AF3(klhgR.w, klhgG.w, klhgB.w));   // g
    FsrEasuTapF(aC, aW, AF2(1.0, 2.0) - pp, dir, len2, lob, clp, AF3(zzonR.z, zzonG.z, zzonB.z));   // o
    FsrEasuTapF(aC, aW, AF2(0.0, 2.0) - pp, dir, len2, lob, clp, AF3(zzonR.w, zzonG.w, zzonB.w));   // n
    pix = min(max4, max(min4, aC * AF3_(ARcpF1(aW))));
    return true;
}

float4 PSMain(float4 position : SV_Position) : SV_Target0
{
    const float2 ip = position.xy - gConstants.outputOrigin;
    const float2 rcpIn = gConstants.invSource;
    const float2 translate = gConstants.sourceOverOutput;
    const AU4 con0 = asuint(float4(translate, 0.5 * translate - 0.5));
    const AU4 con1 = asuint(float4(rcpIn, rcpIn.x, -rcpIn.y));
    const AU4 con2 = asuint(float4(-rcpIn.x, 2.0 * rcpIn.y, rcpIn.x, 2.0 * rcpIn.y));
    const AU4 con3 = asuint(float4(0.0, 4.0 * rcpIn.y, 0.0, 0.0));
    const float2 uv = ip / gConstants.outputSize;
    const float4 bilinear = gInput.SampleLevel(gSampler, uv, 0);
    AF3 color;
    if (!FsrEasuFlatF(color, AU2(ip), con0, con1, con2, con3, gConstants.flatThreshold))
        color = bilinear.rgb;
    return float4(color, bilinear.a);
}
