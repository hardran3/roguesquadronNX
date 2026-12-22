// RT64: SMAA 1x custom shading language glue for RT64 push constants and descriptor bindings.
// SMAA is MIT licensed: Copyright (C) 2013 Jorge Jimenez, Jose I. Echevarria, Belen Masia,
// Fernando Navarro and Diego Gutierrez (see SMAA.hlsl and the original SMAA licence notice).

#define SMAA_RT_METRICS float4(gConstants.invResolution, gConstants.resolution)
#define SMAA_CUSTOM_SL 1
#define SMAA_LINEAR_SAMPLER gSampler

#define SMAATexture2D(tex) Texture2D<float4> tex
#define SMAATexturePass2D(tex) tex
#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(SMAA_LINEAR_SAMPLER, coord, 0)
#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(SMAA_LINEAR_SAMPLER, coord, 0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(SMAA_LINEAR_SAMPLER, coord, 0, offset)
#define SMAASample(tex, coord) tex.SampleLevel(SMAA_LINEAR_SAMPLER, coord, 0)
#define SMAASamplePoint(tex, coord) tex.SampleLevel(SMAA_LINEAR_SAMPLER, coord, 0)
#define SMAASampleOffset(tex, coord, offset) tex.SampleLevel(SMAA_LINEAR_SAMPLER, coord, 0, offset)
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]

// Medium preset: 8 search steps, no diagonal or corner detection (the same preset renut uses).
#define SMAA_PRESET_MEDIUM 1

#include "SMAA.hlsl"
