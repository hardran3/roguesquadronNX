// RT64 - Switch post-processing constants: FSR1 EASU/RCAS, MAKO and SMAA 1x passes.

#pragma once

#include "shared/rt64_hlsl.h"

#ifdef HLSL_CPU
namespace interop {
#endif
    // FSR1 EASU: invSource = 1 / source size, sourceOverOutput = source size / output size,
    // outputOrigin and outputSize = the picture viewport in the target, flatThreshold = green span below which a pixel takes the bilinear sample.
    struct RS64FsrEasuCB {
        float2 invSource;
        float2 sourceOverOutput;
        float2 outputOrigin;
        float2 outputSize;
        float flatThreshold;
        float padding;
    };

    // FSR1 RCAS: sharpness = exp2(-stops), flatThreshold = green span below which a pixel keeps its colour.
    struct RS64FsrRcasCB {
        float sharpness;
        float flatThreshold;
        float padding0;
        float padding1;
    };

    // MAKO: sourceSize = source size in texels, invSource = 1 / source size, outputOrigin/outputSize = picture viewport in the target,
    // sharpness 0..1, flatThreshold.
    struct RS64MakoCB {
        float2 sourceSize;
        float2 invSource;
        float2 outputOrigin;
        float2 outputSize;
        float sharpness;
        float flatThreshold;
    };

    // SMAA: invResolution = 1 / target size, resolution = target size in texels.
    struct RS64SmaaCB {
        float2 invResolution;
        float2 resolution;
    };
#ifdef HLSL_CPU
};
#endif
