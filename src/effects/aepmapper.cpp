/*
    SPDX-FileCopyrightText: 2025 Kdenlive contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "aepmapper.hpp"
#include "ae_effects_registry.hpp"

#include <QRegularExpression>
#include <QSet>
#include <QtMath>

const AEParam *AepMapper::findParam(const AEEffect &effect, const QString &idFragment)
{
    for (const AEParam &p : effect.params) {
        if (p.id.contains(idFragment)) {
            return &p;
        }
    }
    return nullptr;
}

double AepMapper::paramValue(const AEEffect &effect, const QString &idFragment, double defaultVal)
{
    const AEParam *p = findParam(effect, idFragment);
    return p ? p->value : defaultVal;
}

const AEParam *AepMapper::findParamByDisplayName(const AEEffect &effect, const QString &nameFragment)
{
    for (const AEParam &p : effect.params) {
        if (p.displayName.contains(nameFragment)) {
            return &p;
        }
    }
    return nullptr;
}

double AepMapper::paramValueByDisplayName(const AEEffect &effect, const QString &nameFragment, double defaultVal)
{
    const AEParam *p = findParamByDisplayName(effect, nameFragment);
    return p ? p->value : defaultVal;
}

AepMapper::MltMapping AepMapper::mapEffect(const AEEffect &aeEffect)
{
    MltMapping result;
    const QString &mn = aeEffect.matchName;

    // Look up in registry for status-aware logging
    const AeEffectEntry *entry = aeRegistryLookup(QLatin1String(mn.toLatin1().constData()));
    if (entry) {
        if (entry->status == AeEffectStatus::Skip) {
            qWarning() << "AEP MAPPER: skipping" << mn << "(" << entry->displayName << ") — intentionally excluded";
            result.supported = false;
            return result;
        }
        qWarning() << "AEP MAPPER: effect" << mn << "(" << entry->displayName << ") status:"
                   << (entry->status == AeEffectStatus::Implemented ? "implemented"
                       : entry->status == AeEffectStatus::Stub      ? "stub (not yet implemented)"
                                                                    : "unsupported");
    } else {
        qWarning() << "AEP MAPPER: effect" << mn << "— NOT in registry (third-party or unknown)";
    }

    // Most mapped effects use ae.* GPU shader effects with shader_param.* keys.
    // Temporal effects (e.g. posterize_time) use native MLT filters with direct param keys.

    if (mn == QLatin1String("ADBE Gaussian Blur 2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.gaussian_blur");
        double blur = paramValue(aeEffect, QStringLiteral("-0001"), 10.0);
        eff.params[QStringLiteral("shader_param.blurriness")] = QString::number(qBound(0.0, blur, 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Glo2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.glow");
        // -0001=Blend Mode, -0002=Radius, -0003=Intensity, -0004=Threshold
        int blendMode = qRound(paramValue(aeEffect, QStringLiteral("-0001"), 1.0));
        double radius = paramValue(aeEffect, QStringLiteral("-0002"), 50.0);
        double intensity = paramValue(aeEffect, QStringLiteral("-0003"), 50.0);
        double threshold = paramValue(aeEffect, QStringLiteral("-0004"), 50.0);
        eff.params[QStringLiteral("shader_param.blend_mode")] = QString::number(qBound(1, blendMode, 2));
        eff.params[QStringLiteral("shader_param.radius")] = QString::number(qBound(0.0, radius, 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.intensity")] = QString::number(qBound(0.0, intensity, 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.threshold")] = QString::number(qBound(0.0, threshold, 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Optics Compensation")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.optics_compensation");
        double fov = paramValue(aeEffect, QStringLiteral("-0001"), 45.0);
        eff.params[QStringLiteral("shader_param.fov")] = QString::number(qBound(0.0, fov, 180.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Noise HLS2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.noise_hls");
        double amount = paramValue(aeEffect, QStringLiteral("-0001"), 25.0);
        eff.params[QStringLiteral("shader_param.noise_amount")] = QString::number(qBound(0.0, amount, 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Lumetri")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.lumetri");
        double exposure = paramValueByDisplayName(aeEffect, QStringLiteral("Exposure"), 0.0);
        double blacks = paramValueByDisplayName(aeEffect, QStringLiteral("Blacks"), 0.0);
        eff.params[QStringLiteral("shader_param.exposure")] = QString::number(qBound(-4.0, exposure, 4.0), 'f', 2);
        eff.params[QStringLiteral("shader_param.blacks")] = QString::number(qBound(-100.0, blacks, 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Luma Key")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.luma_key");
        double threshold = paramValue(aeEffect, QStringLiteral("-0001"), 128.0);
        eff.params[QStringLiteral("shader_param.threshold")] = QString::number(qBound(0.0, threshold, 255.0), 'f', 0);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Fill")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.fill");
        // AE Fill color: first cdat is red component as float 0-1
        // Without full RGB extraction, use warm default (0.78, 0.58, 0.25)
        double colorR = paramValue(aeEffect, QStringLiteral("-0002"), 0.78);
        double opacity = paramValue(aeEffect, QStringLiteral("-0007"), 100.0);
        eff.params[QStringLiteral("shader_param.color_r")] = QString::number(qBound(0.0, colorR, 1.0), 'f', 3);
        eff.params[QStringLiteral("shader_param.color_g")] = QStringLiteral("0.580");
        eff.params[QStringLiteral("shader_param.color_b")] = QStringLiteral("0.250");
        eff.params[QStringLiteral("shader_param.opacity")] = QString::number(qBound(0.0, opacity, 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Shift Channels")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.shift_channels");
        // AE values: 1=Red, 2=Green, 3=Blue, 4=Alpha, 5=Full, 6=Off — same as shader
        int takeR = qRound(paramValue(aeEffect, QStringLiteral("-0001"), 1.0));
        int takeG = qRound(paramValue(aeEffect, QStringLiteral("-0002"), 2.0));
        int takeB = qRound(paramValue(aeEffect, QStringLiteral("-0003"), 3.0));
        int takeA = qRound(paramValue(aeEffect, QStringLiteral("-0004"), 4.0));
        eff.params[QStringLiteral("shader_param.take_red")] = QString::number(qBound(1, takeR, 6));
        eff.params[QStringLiteral("shader_param.take_green")] = QString::number(qBound(1, takeG, 6));
        eff.params[QStringLiteral("shader_param.take_blue")] = QString::number(qBound(1, takeB, 6));
        eff.params[QStringLiteral("shader_param.take_alpha")] = QString::number(qBound(1, takeA, 6));
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE Posterize Time")) {
        // Temporal effect — native MLT filter, not a GPU shader
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("posterize_time");
        double fps = paramValueByDisplayName(aeEffect, QStringLiteral("Frame Rate"), 12.0);
        eff.params[QStringLiteral("frame_rate")] = QString::number(qBound(1.0, fps, 120.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;
    } else if (mn == QLatin1String("ADBE CurvesCustom")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.curves");
        // Curves control-point data can't be extracted from AEP cdat.
        // Use identity defaults — user adjusts in Kdenlive.
        eff.params[QStringLiteral("shader_param.shadows")] = QStringLiteral("0");
        eff.params[QStringLiteral("shader_param.midtones")] = QStringLiteral("0");
        eff.params[QStringLiteral("shader_param.highlights")] = QStringLiteral("0");
        result.effects.append(eff);
        result.supported = true;

        // ── Tint ──
    } else if (mn == QLatin1String("ADBE Tint")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.tint");
        eff.params[QStringLiteral("shader_param.amount")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Amount to Tint"), 100.0), 100.0), 'f', 1);
        // Color params (Map Black To, Map White To) require multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Ramp ──
    } else if (mn == QLatin1String("ADBE Ramp")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.ramp");
        eff.params[QStringLiteral("shader_param.ramp_shape")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Ramp Shape"), 1.0)));
        eff.params[QStringLiteral("shader_param.blend")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Blend With Original"), 0.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.scatter")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Ramp Scatter"), 0.0), 450.0), 'f', 1);
        // Color and position params require multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Tile ──
    } else if (mn == QLatin1String("ADBE Tile")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.tile");
        eff.params[QStringLiteral("shader_param.tile_width")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Tile Width"), 100.0), 400.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.tile_height")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Tile Height"), 100.0), 400.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.mirror_edges")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Mirror Edges"), 0.0)));
        // Position param (Tile Center) requires multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Drop Shadow ──
    } else if (mn == QLatin1String("ADBE Drop Shadow")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.drop_shadow");
        eff.params[QStringLiteral("shader_param.opacity")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Opacity"), 128.0), 255.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.direction")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Direction"), 135.0), 360.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.distance")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Distance"), 10.0), 150.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.softness")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Softness"), 10.0), 250.0), 'f', 1);
        // Color param (Shadow Color) requires multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Invert ──
    } else if (mn == QLatin1String("ADBE Invert")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.invert");
        eff.params[QStringLiteral("shader_param.channel")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Channel"), 1.0)));
        eff.params[QStringLiteral("shader_param.blend")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Blend With Original"), 0.0), 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;

        // ── Tritone ──
    } else if (mn == QLatin1String("ADBE Tritone")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.tritone");
        eff.params[QStringLiteral("shader_param.blend")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Blend With Original"), 100.0), 100.0), 'f', 1);
        // Color params (Highlights, Midtones, Shadows) require multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Sharpen ──
    } else if (mn == QLatin1String("ADBE Sharpen")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.sharpen");
        eff.params[QStringLiteral("shader_param.sharpen_amount")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Sharpen Amount"), 0.0), 500.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;

        // ── Threshold ──
    } else if (mn == QLatin1String("ADBE Threshold2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.threshold");
        eff.params[QStringLiteral("shader_param.level")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Level"), 128.0), 255.0), 'f', 0);
        result.effects.append(eff);
        result.supported = true;

        // ── Box Blur ──
    } else if (mn == QLatin1String("ADBE Box Blur2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.box_blur");
        eff.params[QStringLiteral("shader_param.blur_radius")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Blur Radius"), 10.0), 500.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.iterations")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Iterations"), 1.0), 20.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.repeat_edge")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Repeat Edge Pixels"), 1.0)));
        result.effects.append(eff);
        result.supported = true;

        // ── Fast Blur (Legacy) ──
    } else if (mn == QLatin1String("ADBE Fast Blur")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.fast_blur");
        eff.params[QStringLiteral("shader_param.blurriness")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Blurriness"), 0.0), 1000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.blur_dimensions")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Blur Dimensions"), 1.0)));
        eff.params[QStringLiteral("shader_param.repeat_edge")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Repeat Edge Pixels"), 1.0)));
        result.effects.append(eff);
        result.supported = true;

        // ── Noise ──
    } else if (mn == QLatin1String("ADBE Noise")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.noise");
        eff.params[QStringLiteral("shader_param.noise_amount")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Amount of Noise"), 50.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.noise_type")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Noise Type"), 1.0)));
        eff.params[QStringLiteral("shader_param.clipping")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Clipping"), 1.0)));
        result.effects.append(eff);
        result.supported = true;

        // ── Color Balance (HLS) ──
    } else if (mn == QLatin1String("ADBE Color Balance (HLS)")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.color_balance_hls");
        eff.params[QStringLiteral("shader_param.hue")] =
            QString::number(qBound(-180.0, paramValueByDisplayName(aeEffect, QStringLiteral("Hue"), 0.0), 180.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.lightness")] =
            QString::number(qBound(-100.0, paramValueByDisplayName(aeEffect, QStringLiteral("Lightness"), 0.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.saturation")] =
            QString::number(qBound(-100.0, paramValueByDisplayName(aeEffect, QStringLiteral("Saturation"), 0.0), 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;

        // ── Minimax ──
    } else if (mn == QLatin1String("ADBE Minimax")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.minimax");
        eff.params[QStringLiteral("shader_param.operation")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Operation"), 1.0)));
        eff.params[QStringLiteral("shader_param.radius")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Radius"), 1.0), 100.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.channel")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Channel"), 1.0)));
        eff.params[QStringLiteral("shader_param.direction")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Direction"), 1.0)));
        result.effects.append(eff);
        result.supported = true;

        // ── Emboss ──
    } else if (mn == QLatin1String("ADBE Emboss")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.emboss");
        eff.params[QStringLiteral("shader_param.direction")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Direction"), 135.0), 360.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.relief")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Relief"), 2.0), 20.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.contrast")] =
            QString::number(qBound(50.0, paramValueByDisplayName(aeEffect, QStringLiteral("Contrast"), 100.0), 500.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.blend")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Blend With Original"), 0.0), 100.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;

        // ── Pro Levels ──
    } else if (mn == QLatin1String("ADBE Pro Levels2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.pro_levels");
        // RGB master channel — first matches in flattened AE param list
        eff.params[QStringLiteral("shader_param.rgb_in_black")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Input Black"), 0.0), 255.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.rgb_in_white")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Input White"), 255.0), 255.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.rgb_gamma")] =
            QString::number(qBound(0.1, paramValueByDisplayName(aeEffect, QStringLiteral("Gamma"), 1.0), 10.0), 'f', 2);
        eff.params[QStringLiteral("shader_param.rgb_out_black")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Output Black"), 0.0), 255.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.rgb_out_white")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Output White"), 255.0), 255.0), 'f', 0);
        // Per-channel (R/G/B/A) params share display names with RGB — cannot disambiguate; using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Turbulent Displace ──
    } else if (mn == QLatin1String("ADBE Turbulent Displace")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.turbulent_displace");
        eff.params[QStringLiteral("shader_param.displacement")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Displacement"), 0.0)));
        eff.params[QStringLiteral("shader_param.amount")] =
            QString::number(qBound(-1000.0, paramValueByDisplayName(aeEffect, QStringLiteral("Amount"), 50.0), 1000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.size")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Size"), 100.0), 1000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.complexity")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Complexity"), 1.0), 10.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.evolution")] =
            QString::number(qBound(-3600.0, paramValueByDisplayName(aeEffect, QStringLiteral("Evolution"), 0.0), 3600.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.random_seed")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Random Seed"), 0.0)));
        eff.params[QStringLiteral("shader_param.pinning")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Pinning"), 0.0)));
        // Position param (Offset Turbulence) requires multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Exposure ──
    } else if (mn == QLatin1String("ADBE Exposure2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.exposure");
        eff.params[QStringLiteral("shader_param.channels")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Channels"), 0.0)));
        eff.params[QStringLiteral("shader_param.master_exposure")] =
            QString::number(qBound(-20.0, paramValueByDisplayName(aeEffect, QStringLiteral("Exposure"), 0.0), 20.0), 'f', 2);
        eff.params[QStringLiteral("shader_param.master_offset")] =
            QString::number(qBound(-0.5, paramValueByDisplayName(aeEffect, QStringLiteral("Offset"), 0.0), 0.5), 'f', 4);
        eff.params[QStringLiteral("shader_param.master_gamma")] =
            QString::number(qBound(0.01, paramValueByDisplayName(aeEffect, QStringLiteral("Gamma Correction"), 1.0), 9.99), 'f', 2);
        // Per-channel params share similar names — cannot disambiguate; using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Photo Filter ──
    } else if (mn == QLatin1String("ADBE PhotoFilterPS")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.photo_filter");
        eff.params[QStringLiteral("shader_param.density")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Density"), 25.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.preserve_luminosity")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Preserve Luminosity"), 1.0)));
        // Color param requires multi-component extraction — using shader defaults (warm filter)
        result.effects.append(eff);
        result.supported = true;

        // ── Fractal Noise ──
    } else if (mn == QLatin1String("ADBE Fractal Noise")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.fractal_noise");
        eff.params[QStringLiteral("shader_param.fractal_type")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Fractal Type"), 0.0)));
        eff.params[QStringLiteral("shader_param.noise_type")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Noise Type"), 2.0)));
        eff.params[QStringLiteral("shader_param.invert")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Invert"), 0.0)));
        eff.params[QStringLiteral("shader_param.contrast")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Contrast"), 100.0), 10000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.brightness")] =
            QString::number(qBound(-1000.0, paramValueByDisplayName(aeEffect, QStringLiteral("Brightness"), 0.0), 1000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.overflow")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Overflow"), 0.0)));
        eff.params[QStringLiteral("shader_param.opacity")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Opacity"), 100.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.complexity")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Complexity"), 6.0), 20.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.evolution")] =
            QString::number(qBound(-36000.0, paramValueByDisplayName(aeEffect, QStringLiteral("Evolution"), 0.0), 36000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.random_seed")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Random Seed"), 0.0)));
        eff.params[QStringLiteral("shader_param.rotation")] =
            QString::number(qBound(-3600.0, paramValueByDisplayName(aeEffect, QStringLiteral("Rotation"), 0.0), 3600.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.uniform_scaling")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Uniform Scaling"), 1.0)));
        eff.params[QStringLiteral("shader_param.scale")] =
            QString::number(qBound(2.0, paramValueByDisplayName(aeEffect, QStringLiteral("Scale"), 100.0), 10000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.scale_w")] =
            QString::number(qBound(2.0, paramValueByDisplayName(aeEffect, QStringLiteral("Scale Width"), 100.0), 10000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.scale_h")] =
            QString::number(qBound(2.0, paramValueByDisplayName(aeEffect, QStringLiteral("Scale Height"), 100.0), 10000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.sub_influence")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Sub Influence"), 70.0), 400.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.sub_scaling")] =
            QString::number(qBound(2.0, paramValueByDisplayName(aeEffect, QStringLiteral("Sub Scaling"), 56.0), 200.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.sub_rotation")] =
            QString::number(qBound(-3600.0, paramValueByDisplayName(aeEffect, QStringLiteral("Sub Rotation"), 0.0), 3600.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.cycle_evolution")] =
            QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Cycle Evolution"), 0.0)));
        eff.params[QStringLiteral("shader_param.cycle_rev")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Revolutions"), 1.0), 100.0), 'f', 1);
        // Position params (Offset Turbulence, Sub Offset) require multi-component extraction — using shader defaults
        result.effects.append(eff);
        result.supported = true;

        // ── Venetian Blinds ──
    } else if (mn == QLatin1String("ADBE Venetian Blinds")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.venetian_blinds");
        eff.params[QStringLiteral("shader_param.completion")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Transition Completion"), 0.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.direction")] =
            QString::number(qBound(-3600.0, paramValueByDisplayName(aeEffect, QStringLiteral("Direction"), 0.0), 3600.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.width")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Width"), 6.0), 500.0), 'f', 1);
        result.effects.append(eff);
        result.supported = true;

        // ── Wave Warp ──
    } else if (mn == QLatin1String("ADBE Wave Warp")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.wave_warp");
        eff.params[QStringLiteral("shader_param.wave_type")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Wave Type"), 0.0)));
        eff.params[QStringLiteral("shader_param.wave_height")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Wave Height"), 10.0), 500.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.wave_width")] =
            QString::number(qBound(1.0, paramValueByDisplayName(aeEffect, QStringLiteral("Wave Width"), 200.0), 4000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.direction")] =
            QString::number(qBound(-3600.0, paramValueByDisplayName(aeEffect, QStringLiteral("Direction"), 0.0), 3600.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.wave_speed")] =
            QString::number(qBound(-50.0, paramValueByDisplayName(aeEffect, QStringLiteral("Wave Speed"), 1.0), 50.0), 'f', 2);
        eff.params[QStringLiteral("shader_param.pinning")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Pinning"), 0.0)));
        eff.params[QStringLiteral("shader_param.phase")] =
            QString::number(qBound(-3600.0, paramValueByDisplayName(aeEffect, QStringLiteral("Phase"), 0.0), 3600.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.antialias")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Antialiasing"), 0.0)));
        result.effects.append(eff);
        result.supported = true;

        // ── Noise Alpha ──
    } else if (mn == QLatin1String("ADBE Noise Alpha2")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.noise_alpha");
        eff.params[QStringLiteral("shader_param.noise_amount")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Amount of Noise"), 50.0), 100.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.noise_type")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Noise Type"), 0.0)));
        eff.params[QStringLiteral("shader_param.noise_phase")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Noise Phase"), 0.0), 36000.0), 'f', 1);
        eff.params[QStringLiteral("shader_param.clipping")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Clipping"), 0.0)));
        result.effects.append(eff);
        result.supported = true;

        // ── Remove Color Matting ──
    } else if (mn == QLatin1String("ADBE Remove Color Matting")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.remove_color_matting");
        // All params are color components — cannot extract from AEP; using shader defaults (black)
        result.effects.append(eff);
        result.supported = true;

        // ── Median ──
    } else if (mn == QLatin1String("ADBE Median")) {
        MltEffect eff;
        eff.mltEffectId = QStringLiteral("ae.median");
        eff.params[QStringLiteral("shader_param.radius")] =
            QString::number(qBound(0.0, paramValueByDisplayName(aeEffect, QStringLiteral("Radius"), 1.0), 20.0), 'f', 0);
        eff.params[QStringLiteral("shader_param.operate_on")] = QString::number(qRound(paramValueByDisplayName(aeEffect, QStringLiteral("Operate On"), 0.0)));
        result.effects.append(eff);
        result.supported = true;

    } else {
        if (entry && entry->status == AeEffectStatus::Stub) {
            qWarning() << "AEP MAPPER: STUB (known, not yet implemented):" << mn << "(" << entry->displayName << ")" << "[" << entry->category << "]";
        } else if (entry && entry->status == AeEffectStatus::Unsupported) {
            qWarning() << "AEP MAPPER: UNSUPPORTED (cannot map):" << mn << "(" << entry->displayName << ")";
        } else {
            qWarning() << "AEP MAPPER: UNKNOWN effect (not in registry):" << mn;
        }
        result.supported = false;
    }

    return result;
}

QDomDocument AepMapper::toEffectGroupXml(const QVector<AEEffectParade> &parades, const QString &presetName)
{
    QDomDocument doc;
    if (parades.isEmpty()) {
        return doc;
    }

    // Merge unique effects from all parades
    // Use matchName as the dedup key
    QVector<AEEffect> mergedEffects;
    QSet<QString> seenEffects;

    // First, find the "best" parade (most mappable effects)
    int bestIdx = 0;
    int bestCount = 0;
    for (int i = 0; i < parades.size(); ++i) {
        int count = 0;
        for (const AEEffect &eff : parades[i].effects) {
            MltMapping m = mapEffect(eff);
            if (m.supported) count++;
        }
        if (count > bestCount) {
            bestCount = count;
            bestIdx = i;
        }
    }

    // Start with best parade's effects
    for (const AEEffect &eff : parades[bestIdx].effects) {
        if (!seenEffects.contains(eff.matchName)) {
            mergedEffects.append(eff);
            seenEffects.insert(eff.matchName);
        }
    }

    // Merge in unique effects from other parades
    for (int i = 0; i < parades.size(); ++i) {
        if (i == bestIdx) continue;
        for (const AEEffect &eff : parades[i].effects) {
            if (!seenEffects.contains(eff.matchName)) {
                mergedEffects.append(eff);
                seenEffects.insert(eff.matchName);
            }
        }
    }

    // Build XML
    QDomProcessingInstruction xmlDecl = doc.createProcessingInstruction(QStringLiteral("xml"),
                                                                        QStringLiteral("version=\"1.0\""));
    doc.appendChild(xmlDecl);

    // Sanitize preset name for use as XML id
    QString safeId = QStringLiteral("AE_") + presetName;
    safeId.replace(QLatin1Char(' '), QLatin1Char('_'));
    safeId.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")), QString());

    QDomElement root = doc.createElement(QStringLiteral("effectgroup"));
    root.setAttribute(QStringLiteral("id"), safeId);
    doc.appendChild(root);

    int mappedCount = 0;
    for (const AEEffect &aeEffect : mergedEffects) {
        MltMapping mapping = mapEffect(aeEffect);
        if (!mapping.supported) continue;

        for (const MltEffect &mltEff : mapping.effects) {
            QDomElement effectEl = doc.createElement(QStringLiteral("effect"));
            effectEl.setAttribute(QStringLiteral("id"), mltEff.mltEffectId);

            for (auto it = mltEff.params.constBegin(); it != mltEff.params.constEnd(); ++it) {
                QDomElement propEl = doc.createElement(QStringLiteral("property"));
                propEl.setAttribute(QStringLiteral("name"), it.key());
                propEl.appendChild(doc.createTextNode(it.value()));
                effectEl.appendChild(propEl);
            }

            root.appendChild(effectEl);
            mappedCount++;
        }
    }

    // Add name and description
    QDomElement nameEl = doc.createElement(QStringLiteral("name"));
    nameEl.appendChild(doc.createTextNode(presetName));
    root.appendChild(nameEl);

    QDomElement descEl = doc.createElement(QStringLiteral("description"));
    descEl.appendChild(doc.createTextNode(
        QStringLiteral("Imported from %1.aep (%2 effects mapped)")
            .arg(presetName)
            .arg(mappedCount)));
    root.appendChild(descEl);

    if (mappedCount == 0) {
        return QDomDocument(); // Return empty doc if nothing was mapped
    }

    return doc;
}
