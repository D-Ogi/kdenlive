/*
    SPDX-FileCopyrightText: 2025 Kdenlive contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

    Auto-generated from ae_effects_registry.json — do not edit manually.
    Source: after-effects-scripting-guide/docs/matchnames/effects/firstparty.md
*/

#pragma once

#include <QLatin1String>

/**
 * @brief Implementation status of an AE effect mapping.
 */
enum class AeEffectStatus {
    Implemented, ///< Has a dedicated ae.* GPU shader effect
    Stub,        ///< Known effect, recognized but no shader yet
    Skip,        ///< UI-only or intentionally excluded
    Unsupported  ///< Cannot be meaningfully mapped (3D, simulation, audio, etc.)
};

/**
 * @brief Registry entry for one After Effects first-party effect.
 */
struct AeEffectEntry
{
    const char *matchName;
    const char *displayName;
    const char *category;
    AeEffectStatus status;
};

// clang-format off
static constexpr AeEffectEntry s_aeEffectsRegistry[] = {
    // ── 3D Channel ──
    {"ADBE AUX CHANNEL EXTRACT",    "3D Channel Extract",           "3D Channel",         AeEffectStatus::Unsupported},
    {"ADBE DEPTH MATTE",            "Depth Matte",                  "3D Channel",         AeEffectStatus::Unsupported},
    {"ADBE DEPTH FIELD",            "Depth of Field",               "3D Channel",         AeEffectStatus::Unsupported},
    {"EXtractoR",                   "EXtractoR",                    "3D Channel",         AeEffectStatus::Unsupported},
    {"ADBE FOG_3D",                 "Fog 3D",                       "3D Channel",         AeEffectStatus::Unsupported},
    {"ADBE ID MATTE",               "ID Matte",                     "3D Channel",         AeEffectStatus::Unsupported},
    {"IDentifier",                  "IDentifier",                   "3D Channel",         AeEffectStatus::Unsupported},

    // ── Audio ──
    {"ADBE Aud Reverse",            "Backwards",                    "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud BT",                 "Bass & Treble",                "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud Delay",              "Delay",                        "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud_Flange",             "Flange & Chorus",              "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud HiLo",               "High-Low Pass",                "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud Modulator",          "Modulator",                    "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Param EQ",               "Parametric EQ",                "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud Reverb",             "Reverb",                       "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud Stereo Mixer",       "Stereo Mixer",                 "Audio",              AeEffectStatus::Unsupported},
    {"ADBE Aud Tone",               "Tone",                         "Audio",              AeEffectStatus::Unsupported},

    // ── Blur & Sharpen ──
    {"ADBE Bilateral",              "Bilateral Blur",               "Blur & Sharpen",     AeEffectStatus::Stub},
    {"ADBE Camera Lens Blur",       "Camera Lens Blur",             "Blur & Sharpen",     AeEffectStatus::Stub},
    {"ADBE CameraShakeDeblur",      "Camera-Shake Deblur",          "Blur & Sharpen",     AeEffectStatus::Unsupported},
    {"CS CrossBlur",                "CC Cross Blur",                "Blur & Sharpen",     AeEffectStatus::Stub},
    {"CC Radial Blur",              "CC Radial Blur",               "Blur & Sharpen",     AeEffectStatus::Stub},
    {"CC Radial Fast Blur",         "CC Radial Fast Blur",          "Blur & Sharpen",     AeEffectStatus::Stub},
    {"CC Vector Blur",              "CC Vector Blur",               "Blur & Sharpen",     AeEffectStatus::Unsupported},
    {"ADBE Channel Blur",           "Channel Blur",                 "Blur & Sharpen",     AeEffectStatus::Stub},
    {"ADBE Compound Blur",          "Compound Blur",                "Blur & Sharpen",     AeEffectStatus::Unsupported},
    {"ADBE Motion Blur",            "Directional Blur",             "Blur & Sharpen",     AeEffectStatus::Stub},
    {"ADBE Box Blur2",              "Fast Box Blur",                "Blur & Sharpen",     AeEffectStatus::Implemented},
    {"ADBE Gaussian Blur 2",        "Gaussian Blur",                "Blur & Sharpen",     AeEffectStatus::Implemented},
    {"ADBE Radial Blur",            "Radial Blur",                  "Blur & Sharpen",     AeEffectStatus::Stub},
    {"ADBE Sharpen",                "Sharpen",                      "Blur & Sharpen",     AeEffectStatus::Implemented},
    {"ADBE Smart Blur",             "Smart Blur",                   "Blur & Sharpen",     AeEffectStatus::Stub},
    {"ADBE Unsharp Mask2",          "Unsharp Mask",                 "Blur & Sharpen",     AeEffectStatus::Stub},

    // ── Channel ──
    {"ADBE Arithmetic",             "Arithmetic",                   "Channel",            AeEffectStatus::Stub},
    {"ADBE Blend",                  "Blend",                        "Channel",            AeEffectStatus::Stub},
    {"ADBE Calculations",           "Calculations",                 "Channel",            AeEffectStatus::Unsupported},
    {"CC Composite",                "CC Composite",                 "Channel",            AeEffectStatus::Stub},
    {"ADBE Channel Combiner",       "Channel Combiner",             "Channel",            AeEffectStatus::Stub},
    {"ADBE Compound Arithmetic",    "Compound Arithmetic",          "Channel",            AeEffectStatus::Unsupported},
    {"ADBE Invert",                 "Invert",                       "Channel",            AeEffectStatus::Implemented},
    {"ADBE Minimax",                "Minimax",                      "Channel",            AeEffectStatus::Implemented},
    {"ADBE Remove Color Matting",   "Remove Color Matting",         "Channel",            AeEffectStatus::Implemented},
    {"ADBE Set Channels",           "Set Channels",                 "Channel",            AeEffectStatus::Stub},
    {"ADBE Set Matte3",             "Set Matte",                    "Channel",            AeEffectStatus::Unsupported},
    {"ADBE Shift Channels",         "Shift Channels",               "Channel",            AeEffectStatus::Implemented},
    {"ADBE Solid Composite",        "Solid Composite",              "Channel",            AeEffectStatus::Stub},

    // ── Color Correction ──
    {"ADBE AutoColor",              "Auto Color",                   "Color Correction",   AeEffectStatus::Unsupported},
    {"ADBE AutoContrast",           "Auto Contrast",                "Color Correction",   AeEffectStatus::Unsupported},
    {"ADBE AutoLevels",             "Auto Levels",                  "Color Correction",   AeEffectStatus::Unsupported},
    {"ADBE Black&White",            "Black & White",                "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Brightness & Contrast 2","Brightness & Contrast",        "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Broadcast Colors",       "Broadcast Colors",             "Color Correction",   AeEffectStatus::Unsupported},
    {"CS Color Neutralizer",        "CC Color Neutralizer",         "Color Correction",   AeEffectStatus::Stub},
    {"CC Color Offset",             "CC Color Offset",              "Color Correction",   AeEffectStatus::Stub},
    {"CS Kernel",                   "CC Kernel",                    "Color Correction",   AeEffectStatus::Stub},
    {"CC Toner",                    "CC Toner",                     "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Change Color",           "Change Color",                 "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Change To Color",        "Change to Color",              "Color Correction",   AeEffectStatus::Stub},
    {"ADBE CHANNEL MIXER",          "Channel Mixer",                "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Color Balance 2",        "Color Balance",                "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Color Balance (HLS)",    "Color Balance (HLS)",          "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE Color Link",             "Color Link",                   "Color Correction",   AeEffectStatus::Unsupported},
    {"ADBE Deflicker",              "Color Stabilizer",             "Color Correction",   AeEffectStatus::Unsupported},
    {"APC Colorama",                "Colorama",                     "Color Correction",   AeEffectStatus::Stub},
    {"ADBE CurvesCustom",           "Curves",                       "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE Equalize",               "Equalize",                     "Color Correction",   AeEffectStatus::Unsupported},
    {"ADBE Exposure2",              "Exposure",                     "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE Gamma/Pedestal/Gain2",   "Gamma/Pedestal/Gain",          "Color Correction",   AeEffectStatus::Stub},
    {"ADBE HUE SATURATION",         "Hue/Saturation",               "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Leave Color",            "Leave Color",                  "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Easy Levels2",           "Levels",                       "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Pro Levels2",            "Levels (Individual Controls)", "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE Lumetri",                "Lumetri Color",                "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE PhotoFilterPS",          "Photo Filter",                 "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE PS Arbitrary Map",       "PS Arbitrary Map",             "Color Correction",   AeEffectStatus::Unsupported},
    {"ADBE SelectiveColor",         "Selective Color",              "Color Correction",   AeEffectStatus::Stub},
    {"ADBE ShadowHighlight",        "Shadow/Highlight",             "Color Correction",   AeEffectStatus::Stub},
    {"ADBE Tint",                   "Tint",                         "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE Tritone",                "Tritone",                      "Color Correction",   AeEffectStatus::Implemented},
    {"ADBE Vibrance",               "Vibrance",                     "Color Correction",   AeEffectStatus::Stub},

    // ── Distort ──
    {"ADBE BEZMESH",                "Bezier Warp",                  "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Bulge",                  "Bulge",                        "Distort",            AeEffectStatus::Stub},
    {"CC Bend It",                  "CC Bend It",                   "Distort",            AeEffectStatus::Unsupported},
    {"CC Bender",                   "CC Bender",                    "Distort",            AeEffectStatus::Unsupported},
    {"CC Blobbylize",               "CC Blobbylize",                "Distort",            AeEffectStatus::Unsupported},
    {"CC Flo Motion",               "CC Flo Motion",                "Distort",            AeEffectStatus::Unsupported},
    {"CC Griddler",                 "CC Griddler",                  "Distort",            AeEffectStatus::Unsupported},
    {"CC Lens",                     "CC Lens",                      "Distort",            AeEffectStatus::Stub},
    {"CC Page Turn",                "CC Page Turn",                 "Distort",            AeEffectStatus::Unsupported},
    {"CC Power Pin",                "CC Power Pin",                 "Distort",            AeEffectStatus::Unsupported},
    {"CC Ripple Pulse",             "CC Ripple Pulse",              "Distort",            AeEffectStatus::Stub},
    {"CC Slant",                    "CC Slant",                     "Distort",            AeEffectStatus::Unsupported},
    {"CC Smear",                    "CC Smear",                     "Distort",            AeEffectStatus::Unsupported},
    {"CC Split",                    "CC Split",                     "Distort",            AeEffectStatus::Unsupported},
    {"CC Split 2",                  "CC Split 2",                   "Distort",            AeEffectStatus::Unsupported},
    {"CC Tiler",                    "CC Tiler",                     "Distort",            AeEffectStatus::Stub},
    {"ADBE Corner Pin",             "Corner Pin",                   "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Upscale",                "Detail-preserving Upscale",    "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Displacement Map",       "Displacement Map",             "Distort",            AeEffectStatus::Unsupported},
    {"ADBE LIQUIFY",                "Liquify",                      "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Magnify",                "Magnify",                      "Distort",            AeEffectStatus::Stub},
    {"ADBE MESH WARP",              "Mesh Warp",                    "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Mirror",                 "Mirror",                       "Distort",            AeEffectStatus::Stub},
    {"ADBE Offset",                 "Offset",                       "Distort",            AeEffectStatus::Stub},
    {"ADBE Optics Compensation",    "Optics Compensation",          "Distort",            AeEffectStatus::Implemented},
    {"ADBE Polar Coordinates",      "Polar Coordinates",            "Distort",            AeEffectStatus::Stub},
    {"ADBE RESHAPE",                "Reshape",                      "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Ripple",                 "Ripple",                       "Distort",            AeEffectStatus::Stub},
    {"ADBE Rolling Shutter",        "Rolling Shutter Repair",       "Distort",            AeEffectStatus::Unsupported},
    {"ADBE SCHMEAR",                "Smear",                        "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Spherize",               "Spherize",                     "Distort",            AeEffectStatus::Stub},
    {"ADBE Geometry2",              "Transform",                    "Distort",            AeEffectStatus::Skip},
    {"ADBE Turbulent Displace",     "Turbulent Displace",           "Distort",            AeEffectStatus::Implemented},
    {"ADBE Twirl",                  "Twirl",                        "Distort",            AeEffectStatus::Stub},
    {"ADBE WRPMESH",                "Warp",                         "Distort",            AeEffectStatus::Unsupported},
    {"ADBE SubspaceStabilizer",     "Warp Stabilizer VFX",          "Distort",            AeEffectStatus::Unsupported},
    {"ADBE Wave Warp",              "Wave Warp",                    "Distort",            AeEffectStatus::Implemented},

    // ── Expression Controls ──
    {"ADBE Point3D Control",        "3D Point Control",             "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Angle Control",          "Angle Control",                "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Checkbox Control",       "Checkbox Control",             "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Color Control",          "Color Control",                "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Dropdown Control",       "Dropdown Control",             "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Layer Control",          "Layer Control",                "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Point Control",          "Point Control",                "Expression Controls",AeEffectStatus::Skip},
    {"ADBE Slider Control",         "Slider Control",               "Expression Controls",AeEffectStatus::Skip},

    // ── Generate ──
    {"ADBE 4ColorGradient",         "4-Color Gradient",             "Generate",           AeEffectStatus::Stub},
    {"ADBE Lightning 2",            "Advanced Lightning",           "Generate",           AeEffectStatus::Unsupported},
    {"ADBE AudSpect",               "Audio Spectrum",               "Generate",           AeEffectStatus::Unsupported},
    {"ADBE AudWave",                "Audio Waveform",               "Generate",           AeEffectStatus::Unsupported},
    {"ADBE Laser",                  "Beam",                         "Generate",           AeEffectStatus::Unsupported},
    {"CC Glue Gun",                 "CC Glue Gun",                  "Generate",           AeEffectStatus::Unsupported},
    {"CC Light Burst 2.5",          "CC Light Burst 2.5",           "Generate",           AeEffectStatus::Stub},
    {"CC Light Rays",               "CC Light Rays",                "Generate",           AeEffectStatus::Stub},
    {"CC Light Sweep",              "CC Light Sweep",               "Generate",           AeEffectStatus::Stub},
    {"CS Threads",                  "CC Threads",                   "Generate",           AeEffectStatus::Unsupported},
    {"ADBE Cell Pattern",           "Cell Pattern",                 "Generate",           AeEffectStatus::Stub},
    {"ADBE Checkerboard",           "Checkerboard",                 "Generate",           AeEffectStatus::Stub},
    {"ADBE Circle",                 "Circle",                       "Generate",           AeEffectStatus::Stub},
    {"ADBE ELLIPSE",                "Ellipse",                      "Generate",           AeEffectStatus::Stub},
    {"ADBE Eyedropper Fill",        "Eyedropper Fill",              "Generate",           AeEffectStatus::Unsupported},
    {"ADBE Fill",                   "Fill",                         "Generate",           AeEffectStatus::Implemented},
    {"ADBE Fractal",                "Fractal",                      "Generate",           AeEffectStatus::Stub},
    {"ADBE Ramp",                   "Gradient Ramp",                "Generate",           AeEffectStatus::Implemented},
    {"ADBE Grid",                   "Grid",                         "Generate",           AeEffectStatus::Stub},
    {"ADBE Lens Flare",             "Lens Flare",                   "Generate",           AeEffectStatus::Stub},
    {"ADBE Paint Bucket",           "Paint Bucket",                 "Generate",           AeEffectStatus::Unsupported},
    {"APC Radio Waves",             "Radio Waves",                  "Generate",           AeEffectStatus::Unsupported},
    {"ADBE Scribble Fill",          "Scribble",                     "Generate",           AeEffectStatus::Unsupported},
    {"ADBE Stroke",                 "Stroke",                       "Generate",           AeEffectStatus::Unsupported},
    {"APC Vegas",                   "Vegas",                        "Generate",           AeEffectStatus::Unsupported},
    {"ADBE Write-on",               "Write-on",                     "Generate",           AeEffectStatus::Unsupported},

    // ── Keying ──
    {"ADBE Spill2",                 "Advanced Spill Suppressor",    "Keying",             AeEffectStatus::Stub},
    {"CC Simple Wire Removal",      "CC Simple Wire Removal",       "Keying",             AeEffectStatus::Unsupported},
    {"ADBE Color Difference Key",   "Color Difference Key",         "Keying",             AeEffectStatus::Stub},
    {"ADBE Color Range",            "Color Range",                  "Keying",             AeEffectStatus::Stub},
    {"ADBE Difference Matte2",      "Difference Matte",             "Keying",             AeEffectStatus::Unsupported},
    {"ADBE Extract",                "Extract",                      "Keying",             AeEffectStatus::Stub},
    {"ADBE ATG Extract",            "Inner/Outer Key",              "Keying",             AeEffectStatus::Unsupported},
    {"ADBE KeyCleaner",             "Key Cleaner",                  "Keying",             AeEffectStatus::Unsupported},
    {"Keylight 906",                "Keylight (1.2)",               "Keying",             AeEffectStatus::Unsupported},
    {"ADBE Linear Color Key2",      "Linear Color Key",             "Keying",             AeEffectStatus::Stub},

    // ── Matte ──
    {"ADBE Matte Choker",           "Matte Choker",                 "Matte",              AeEffectStatus::Stub},
    {"ISL MochaShapeImporter",      "mocha shape",                  "Matte",              AeEffectStatus::Unsupported},
    {"ADBE RefineRBMatte",          "Refine Hard Matte",            "Matte",              AeEffectStatus::Unsupported},
    {"ADBE RefineMatte2",           "Refine Soft Matte",            "Matte",              AeEffectStatus::Unsupported},
    {"ADBE Simple Choker",          "Simple Choker",                "Matte",              AeEffectStatus::Stub},

    // ── Noise & Grain ──
    {"VISINF Grain Implant",        "Add Grain",                    "Noise & Grain",      AeEffectStatus::Stub},
    {"ADBE Dust & Scratches",       "Dust & Scratches",             "Noise & Grain",      AeEffectStatus::Unsupported},
    {"ADBE Fractal Noise",          "Fractal Noise",                "Noise & Grain",      AeEffectStatus::Implemented},
    {"VISINF Grain Duplication",    "Match Grain",                  "Noise & Grain",      AeEffectStatus::Unsupported},
    {"ADBE Median",                 "Median",                       "Noise & Grain",      AeEffectStatus::Implemented},
    {"ADBE Noise",                  "Noise",                        "Noise & Grain",      AeEffectStatus::Implemented},
    {"ADBE Noise Alpha2",           "Noise Alpha",                  "Noise & Grain",      AeEffectStatus::Implemented},
    {"ADBE Noise HLS2",             "Noise HLS",                    "Noise & Grain",      AeEffectStatus::Implemented},
    {"ADBE Noise HLS Auto2",        "Noise HLS Auto",               "Noise & Grain",      AeEffectStatus::Stub},
    {"VISINF Grain Removal",        "Remove Grain",                 "Noise & Grain",      AeEffectStatus::Unsupported},
    {"ADBE AIF Perlin Noise 3D",    "Turbulent Noise",              "Noise & Grain",      AeEffectStatus::Stub},

    // ── Obsolete ──
    {"ADBE Luma Key",               "Luma Key",                     "Obsolete",           AeEffectStatus::Implemented},
    {"ADBE Basic 3D",               "Basic 3D",                     "Obsolete",           AeEffectStatus::Unsupported},
    {"ADBE Basic Text2",            "Basic Text",                   "Obsolete",           AeEffectStatus::Unsupported},
    {"ADBE Color Key",              "Color Key",                    "Obsolete",           AeEffectStatus::Stub},
    {"ADBE Fast Blur",              "Fast Blur (Legacy)",           "Obsolete",           AeEffectStatus::Implemented},
    {"ADBE Gaussian Blur",          "Gaussian Blur (Legacy)",       "Obsolete",           AeEffectStatus::Stub},
    {"ADBE Lightning",              "Lightning",                    "Obsolete",           AeEffectStatus::Unsupported},
    {"ADBE Path Text",              "Path Text",                    "Obsolete",           AeEffectStatus::Unsupported},
    {"ADBE Reduce Interlace Flicker","Reduce Interlace Flicker",    "Obsolete",           AeEffectStatus::Unsupported},
    {"ADBE Spill Suppressor",       "Spill Suppressor",             "Obsolete",           AeEffectStatus::Stub},

    // ── Perspective ──
    {"ADBE 3D Tracker",             "3D Camera Tracker",            "Perspective",        AeEffectStatus::Unsupported},
    {"ADBE 3D Glasses2",            "3D Glasses",                   "Perspective",        AeEffectStatus::Unsupported},
    {"ADBE Bevel Alpha",            "Bevel Alpha",                  "Perspective",        AeEffectStatus::Stub},
    {"ADBE Bevel Edges",            "Bevel Edges",                  "Perspective",        AeEffectStatus::Stub},
    {"CC Cylinder",                 "CC Cylinder",                  "Perspective",        AeEffectStatus::Unsupported},
    {"CC Environment",              "CC Environment",               "Perspective",        AeEffectStatus::Unsupported},
    {"CC Sphere",                   "CC Sphere",                    "Perspective",        AeEffectStatus::Stub},
    {"CC Spotlight",                "CC Spotlight",                 "Perspective",        AeEffectStatus::Stub},
    {"ADBE Drop Shadow",            "Drop Shadow",                  "Perspective",        AeEffectStatus::Implemented},
    {"ADBE Radial Shadow",          "Radial Shadow",                "Perspective",        AeEffectStatus::Stub},

    // ── Simulation ──
    {"APC CardDanceCam",            "Card Dance",                   "Simulation",         AeEffectStatus::Unsupported},
    {"APC Caustics",                "Caustics",                     "Simulation",         AeEffectStatus::Unsupported},
    {"CC Ball Action",              "CC Ball Action",               "Simulation",         AeEffectStatus::Unsupported},
    {"CC Bubbles",                  "CC Bubbles",                   "Simulation",         AeEffectStatus::Unsupported},
    {"CC Drizzle",                  "CC Drizzle",                   "Simulation",         AeEffectStatus::Unsupported},
    {"CC Hair",                     "CC Hair",                      "Simulation",         AeEffectStatus::Unsupported},
    {"CC Mr. Mercury",              "CC Mr. Mercury",               "Simulation",         AeEffectStatus::Unsupported},
    {"CC Particle Systems II",      "CC Particle Systems II",       "Simulation",         AeEffectStatus::Unsupported},
    {"CC Particle World",           "CC Particle World",            "Simulation",         AeEffectStatus::Unsupported},
    {"CC Pixel Polly",              "CC Pixel Polly",               "Simulation",         AeEffectStatus::Unsupported},
    {"CSRainfall",                  "CC Rainfall",                  "Simulation",         AeEffectStatus::Unsupported},
    {"CC Scatterize",               "CC Scatterize",                "Simulation",         AeEffectStatus::Unsupported},
    {"CSSnowfall",                  "CC Snowfall",                  "Simulation",         AeEffectStatus::Unsupported},
    {"CC Star Burst",               "CC Star Burst",                "Simulation",         AeEffectStatus::Unsupported},
    {"APC Foam",                    "Foam",                         "Simulation",         AeEffectStatus::Unsupported},
    {"ADBE Playgnd",                "Particle Playground",          "Simulation",         AeEffectStatus::Unsupported},
    {"APC Shatter",                 "Shatter",                      "Simulation",         AeEffectStatus::Unsupported},
    {"APC Wave World",              "Wave World",                   "Simulation",         AeEffectStatus::Unsupported},

    // ── Stylize ──
    {"ADBE Brush Strokes",          "Brush Strokes",                "Stylize",            AeEffectStatus::Stub},
    {"ADBE Cartoonify",             "Cartoon",                      "Stylize",            AeEffectStatus::Stub},
    {"CS BlockLoad",                "CC Block Load",                "Stylize",            AeEffectStatus::Stub},
    {"CC Burn Film",                "CC Burn Film",                 "Stylize",            AeEffectStatus::Stub},
    {"CC Glass",                    "CC Glass",                     "Stylize",            AeEffectStatus::Unsupported},
    {"CS HexTile",                  "CC HexTile",                   "Stylize",            AeEffectStatus::Stub},
    {"CC Kaleida",                  "CC Kaleida",                   "Stylize",            AeEffectStatus::Stub},
    {"CC Mr. Smoothie",             "CC Mr. Smoothie",              "Stylize",            AeEffectStatus::Unsupported},
    {"CC Plastic",                  "CC Plastic",                   "Stylize",            AeEffectStatus::Unsupported},
    {"CC RepeTile",                 "CC RepeTile",                  "Stylize",            AeEffectStatus::Stub},
    {"CC Threshold",                "CC Threshold",                 "Stylize",            AeEffectStatus::Stub},
    {"CC Threshold RGB",            "CC Threshold RGB",             "Stylize",            AeEffectStatus::Stub},
    {"CS Vignette",                 "CC Vignette",                  "Stylize",            AeEffectStatus::Stub},
    {"ADBE Color Emboss",           "Color Emboss",                 "Stylize",            AeEffectStatus::Stub},
    {"ADBE Emboss",                 "Emboss",                       "Stylize",            AeEffectStatus::Implemented},
    {"ADBE Find Edges",             "Find Edges",                   "Stylize",            AeEffectStatus::Stub},
    {"ADBE Glo2",                   "Glow",                         "Stylize",            AeEffectStatus::Implemented},
    {"ADBE Mosaic",                 "Mosaic",                       "Stylize",            AeEffectStatus::Stub},
    {"ADBE Tile",                   "Motion Tile",                  "Stylize",            AeEffectStatus::Implemented},
    {"ADBE Posterize",              "Posterize",                    "Stylize",            AeEffectStatus::Stub},
    {"ADBE Roughen Edges",          "Roughen Edges",                "Stylize",            AeEffectStatus::Unsupported},
    {"ADBE Scatter",                "Scatter",                      "Stylize",            AeEffectStatus::Stub},
    {"ADBE Strobe",                 "Strobe Light",                 "Stylize",            AeEffectStatus::Stub},
    {"ADBE Texturize",              "Texturize",                    "Stylize",            AeEffectStatus::Unsupported},
    {"ADBE Threshold2",             "Threshold",                    "Stylize",            AeEffectStatus::Implemented},

    // ── Synthetic Aperture ──
    {"SYNTHAP CF Color Finesse 2",  "SA Color Finesse 3",           "Synthetic Aperture", AeEffectStatus::Unsupported},

    // ── Text ──
    {"ADBE Numbers2",               "Numbers",                      "Text",               AeEffectStatus::Unsupported},
    {"ADBE Timecode",               "Timecode",                     "Text",               AeEffectStatus::Unsupported},

    // ── Time ──
    {"CC Force Motion Blur",        "CC Force Motion Blur",         "Time",               AeEffectStatus::Unsupported},
    {"CC Wide Time",                "CC Wide Time",                 "Time",               AeEffectStatus::Unsupported},
    {"ADBE Echo",                   "Echo",                         "Time",               AeEffectStatus::Unsupported},
    {"ADBE OFMotionBlur",           "Pixel Motion Blur",            "Time",               AeEffectStatus::Unsupported},
    {"ADBE Posterize Time",         "Posterize Time",               "Time",               AeEffectStatus::Implemented},
    {"ADBE Difference",             "Time Difference",              "Time",               AeEffectStatus::Unsupported},
    {"ADBE Time Displacement",      "Time Displacement",            "Time",               AeEffectStatus::Unsupported},
    {"ADBE Timewarp",               "Timewarp",                     "Time",               AeEffectStatus::Unsupported},

    // ── Transition ──
    {"ADBE Block Dissolve",         "Block Dissolve",               "Transition",         AeEffectStatus::Stub},
    {"APC CardWipeCam",             "Card Wipe",                    "Transition",         AeEffectStatus::Unsupported},
    {"CC Glass Wipe",               "CC Glass Wipe",                "Transition",         AeEffectStatus::Stub},
    {"CC Grid Wipe",                "CC Grid Wipe",                 "Transition",         AeEffectStatus::Stub},
    {"CC Image Wipe",               "CC Image Wipe",                "Transition",         AeEffectStatus::Unsupported},
    {"CC Jaws",                     "CC Jaws",                      "Transition",         AeEffectStatus::Stub},
    {"CC Light Wipe",               "CC Light Wipe",                "Transition",         AeEffectStatus::Stub},
    {"CS LineSweep",                "CC Line Sweep",                "Transition",         AeEffectStatus::Stub},
    {"CC Radial ScaleWipe",         "CC Radial ScaleWipe",          "Transition",         AeEffectStatus::Stub},
    {"CC Scale Wipe",               "CC Scale Wipe",                "Transition",         AeEffectStatus::Stub},
    {"CC Twister",                  "CC Twister",                   "Transition",         AeEffectStatus::Unsupported},
    {"CC WarpoMatic",               "CC WarpoMatic",                "Transition",         AeEffectStatus::Unsupported},
    {"ADBE Gradient Wipe",          "Gradient Wipe",                "Transition",         AeEffectStatus::Stub},
    {"ADBE IRIS_WIPE",              "Iris Wipe",                    "Transition",         AeEffectStatus::Stub},
    {"ADBE Linear Wipe",            "Linear Wipe",                  "Transition",         AeEffectStatus::Stub},
    {"ADBE Radial Wipe",            "Radial Wipe",                  "Transition",         AeEffectStatus::Stub},
    {"ADBE Venetian Blinds",        "Venetian Blinds",              "Transition",         AeEffectStatus::Implemented},

    // ── Utility ──
    {"ADBE Apply Color LUT2",       "Apply Color LUT",              "Utility",            AeEffectStatus::Stub},
    {"CC Overbrights",              "CC Overbrights",               "Utility",            AeEffectStatus::Stub},
    {"ADBE Cineon Converter2",      "Cineon Converter",             "Utility",            AeEffectStatus::Unsupported},
    {"ADBE ProfileToProfile",       "Color Profile Converter",      "Utility",            AeEffectStatus::Unsupported},
    {"ADBE GROW BOUNDS",            "Grow Bounds",                  "Utility",            AeEffectStatus::Unsupported},
    {"ADBE Compander",              "HDR Compander",                "Utility",            AeEffectStatus::Stub},
    {"ADBE HDR ToneMap",            "HDR Highlight Compression",    "Utility",            AeEffectStatus::Stub},
};
// clang-format on

static constexpr int s_aeEffectsRegistrySize = sizeof(s_aeEffectsRegistry) / sizeof(s_aeEffectsRegistry[0]);

/**
 * @brief Look up an AE effect by match name in the registry.
 * @return Pointer to the entry, or nullptr if not found.
 */
inline const AeEffectEntry *aeRegistryLookup(const QLatin1String &matchName)
{
    for (int i = 0; i < s_aeEffectsRegistrySize; ++i) {
        if (matchName == QLatin1String(s_aeEffectsRegistry[i].matchName)) {
            return &s_aeEffectsRegistry[i];
        }
    }
    return nullptr;
}
