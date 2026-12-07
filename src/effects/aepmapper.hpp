/*
    SPDX-FileCopyrightText: 2025 Kdenlive contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "aepparser.hpp"

#include <QDomDocument>
#include <QMap>
#include <QString>
#include <QVector>

/**
 * @brief Maps After Effects effects to ae.* GPU shader equivalents
 * and generates Kdenlive effect-group XML templates.
 *
 * Each AE effect maps to a dedicated ae.* effect (backed by placebo.shader)
 * with shader_param.* keys that match AE parameter ranges directly.
 */
class AepMapper
{
public:
    /// A single effect with its parameter values.
    struct MltEffect
    {
        QString mltEffectId;           ///< e.g. "ae.gaussian_blur"
        QMap<QString, QString> params; ///< shader_param.* name -> value
    };

    /**
     * @brief Result of mapping one AE effect.
     *
     * Each AE effect maps to exactly one ae.* effect (1:1 mapping).
     */
    struct MltMapping
    {
        QVector<MltEffect> effects;
        bool supported{false};
    };

    /**
     * @brief Convert parsed AE effect parades to a Kdenlive <effectgroup> XML.
     *
     * Picks the "best" parade (most mappable effects), or merges unique effects
     * from all parades if the file contains multiple layers.
     *
     * @param parades All parades from the AEP file
     * @param presetName Human-readable name (used as effectgroup id)
     * @return QDomDocument with the effectgroup XML, or empty doc on failure
     */
    static QDomDocument toEffectGroupXml(const QVector<AEEffectParade> &parades, const QString &presetName);

    /**
     * @brief Map a single AE effect to its ae.* GPU shader equivalent.
     */
    static MltMapping mapEffect(const AEEffect &aeEffect);

private:
    /// Find a parameter by partial ID match within an AE effect
    static const AEParam *findParam(const AEEffect &effect, const QString &idFragment);
    static double paramValue(const AEEffect &effect, const QString &idFragment, double defaultVal = 0.0);

    /// Find a parameter by display-name substring (for effects with unstable indices like Lumetri)
    static const AEParam *findParamByDisplayName(const AEEffect &effect, const QString &nameFragment);
    static double paramValueByDisplayName(const AEEffect &effect, const QString &nameFragment, double defaultVal = 0.0);
};
