/*
* ShadingRateGenerator — pluggable shading rate image generators for HM2.
*
* Design goal (作业与效果分离 / strategy-switchable, cf. BVH SplitMethod enum):
*   The original SaschaWillems sample bakes a fixed circular pattern directly
*   into VulkanExample::prepareShadingRateImage(). For the homework we need
*   Content Adaptive (CAVSR) and Motion Adaptive (MAVSR) shading rate, which
*   are *algorithms* independent of the Vulkan resource plumbing.
*
*   This header exposes a single ShadingRateMode enum + a pure function that
*   fills a host-side uint8_t buffer with palette indices. The VulkanExample
*   class stays responsible only for creating/uploading the VkImage; the
*   *policy* of what each texel contains lives here.
*
*   Switching modes is a one-liner (like SplitMethod::NAIVE vs SAH), so the
*   three strategies can be compared without touching render-loop code.
*/
#pragma once

#include <cstdint>
#include <cmath>
#include <vector>
#include <map>

#include <vulkan/vulkan.h>

namespace homework2 {

// Strategy selector — mirrors the BVH SplitMethod pattern from GAMES101.
enum class ShadingRateMode {
    Static,            // Original sample: fixed circular falloff (baseline)
    ContentAdaptive,   // CAVSR: high-frequency/high-luminance regions -> 1x1
    MotionAdaptive,    // MAVSR: low-motion regions -> coarser shading rate
};

// Parameters handed to the generator each frame.
// All inputs are in shading-rate-image texel space (already divided by
// shadingRateTexelSize), so generators do not need to know screen resolution.
struct ShadingRateGenInput {
    uint32_t texelWidth  = 0;
    uint32_t texelHeight = 0;
    float    aspectRatio = 1.0f;          // width/height, for circular fairness

    // --- CAVSR inputs (previous frame analysis) ---
    // luminance variance per texel, range [0,1]; nullptr => uniform.
    const float* luminanceVariance = nullptr;
    // average luminance per texel, range [0,1]; nullptr => 0.5.
    const float* luminanceMean     = nullptr;

    // --- MAVSR inputs ---
    // motion magnitude per texel in pixels, >=0; nullptr => 0 (static).
    const float* motionMagnitude = nullptr;

    // Tunable thresholds (kept here so they can be exposed in UI later).
    float cavsrVarianceThreshold = 0.15f;  // above => keep full rate
    float cavsrLuminanceThreshold = 0.5f;  // bright areas kept sharper
    float mavsrMotionThreshold    = 4.0f;  // pixels; below => coarser rate
};

// Palette index helper: maps a "quality" scalar in [0,1] (1 = finest) to a
// palette entry. The palette order matches the one declared in preparePipelines().
inline uint8_t qualityToPalette(float q)
{
    // q in [0,1]: 1.0 => 1 invocation per pixel (finest), 0.0 => 1/4x4 (coarsest)
    if (q > 0.85f) return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_PIXEL_NV;
    if (q > 0.70f) return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X1_PIXELS_NV;
    if (q > 0.55f) return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_1X2_PIXELS_NV;
    if (q > 0.40f) return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X2_PIXELS_NV;
    if (q > 0.25f) return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_4X2_PIXELS_NV;
    if (q > 0.10f) return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X4_PIXELS_NV;
    return VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_4X4_PIXELS_NV;
}

// Generate the shading-rate palette-index buffer for the given mode.
// Output buffer size must be >= texelWidth * texelHeight.
inline void generateShadingRatePattern(ShadingRateMode mode,
                                       const ShadingRateGenInput& in,
                                       uint8_t* out)
{
    const uint32_t w = in.texelWidth;
    const uint32_t h = in.texelHeight;
    const uint32_t n = w * h;
    if (n == 0) return;

    switch (mode) {
    case ShadingRateMode::Static: {
        // Original sample baseline: circular falloff, finest at center.
        std::map<float, VkShadingRatePaletteEntryNV> patternLookup = {
            { 8.0f,  VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_PIXEL_NV },
            { 12.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X1_PIXELS_NV },
            { 16.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_1X2_PIXELS_NV },
            { 18.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X2_PIXELS_NV },
            { 20.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_4X2_PIXELS_NV },
            { 24.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X4_PIXELS_NV }
        };
        const float defaultRate = VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_4X4_PIXELS_NV;
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                const float dx = (float)w * 0.5f - (float)x;
                const float dy = ((float)h * 0.5f - (float)y) * in.aspectRatio;
                const float dist = std::sqrt(dx * dx + dy * dy);
                uint8_t v = (uint8_t)defaultRate;
                for (auto& p : patternLookup) {
                    if (dist < p.first) { v = p.second; break; }
                }
                out[y * w + x] = v;
            }
        }
        break;
    }

    case ShadingRateMode::ContentAdaptive: {
        // CAVSR: keep full rate where the image has high variance (detail/edges)
        // or high luminance (bright areas where banding is visible). Coarsen
        // flat/dark regions. Falls back to a mild center bias when no analysis
        // data is available yet (first frame).
        for (uint32_t i = 0; i < n; ++i) {
            float quality = 0.5f;  // default mid
            if (in.luminanceVariance) {
                quality = 0.3f + 0.7f * std::min(1.0f, in.luminanceVariance[i] / in.cavsrVarianceThreshold);
            }
            if (in.luminanceMean) {
                // bright regions: boost; dark regions: dampen
                float lum = in.luminanceMean[i];
                if (lum > in.cavsrLuminanceThreshold) {
                    quality += 0.15f * (lum - in.cavsrLuminanceThreshold) / (1.0f - in.cavsrLuminanceThreshold + 1e-6f);
                } else {
                    quality -= 0.20f * (in.cavsrLuminanceThreshold - lum) / (in.cavsrLuminanceThreshold + 1e-6f);
                }
            }
            out[i] = qualityToPalette(std::max(0.0f, std::min(1.0f, quality)));
        }
        break;
    }

    case ShadingRateMode::MotionAdaptive: {
        // MAVSR: low motion => coarser shading is imperceptible (temporal coherence),
        // high motion => keep fine rate to avoid trailing artifacts. Combined with a
        // mild content term so static-but-detailed regions still get decent rate.
        for (uint32_t i = 0; i < n; ++i) {
            float motion = in.motionMagnitude ? in.motionMagnitude[i] : 0.0f;
            // quality rises with motion; static (motion=0) drops to ~0.3.
            float quality = 0.3f + 0.7f * std::min(1.0f, motion / in.mavsrMotionThreshold);
            // Refine: if we have luminance variance, boost detailed static areas.
            if (in.luminanceVariance && in.luminanceVariance[i] > in.cavsrVarianceThreshold) {
                quality = std::max(quality, 0.75f);
            }
            out[i] = qualityToPalette(std::max(0.0f, std::min(1.0f, quality)));
        }
        break;
    }
    }
}

} // namespace homework2
