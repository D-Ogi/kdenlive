// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scriptapi.h"
#include "scriptapi_helpers.h"

#include "dialogs/timeremap.h"

bool ScriptApi::scriptSetEffectExpression(int clipId, const QString &effectId, const QString &paramName, const QString &expression, double baseValue)
{
    // Expression engine is ported in upgrade stage 5 (QJSEngine); until then expressions are unavailable.
    Q_UNUSED(clipId)
    Q_UNUSED(effectId)
    Q_UNUSED(paramName)
    Q_UNUSED(expression)
    Q_UNUSED(baseValue)
    return false;
}

bool ScriptApi::scriptClearEffectExpression(int clipId, const QString &effectId, const QString &paramName)
{
    // Expression engine is ported in upgrade stage 5 (QJSEngine); until then expressions are unavailable.
    Q_UNUSED(clipId)
    Q_UNUSED(effectId)
    Q_UNUSED(paramName)
    return false;
}

QVariantList ScriptApi::scriptGetEffectKeyframes(int clipId, int effectIndex)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return {};
    if (!timeline->model()->isClip(clipId)) return {};

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto listModel = getEffectKeyframeModelAt(stack, effectIndex);
    if (!listModel) return {};

    double fps = pCore->getCurrentFps();
    // Get the first (primary) keyframe model from the list
    KeyframeModel *kfModel = listModel->getKeyModel();
    if (!kfModel) return {};

    QList<GenTime> positions = kfModel->getKeyframePos();
    QVariantList result;
    for (const GenTime &pos : positions) {
        bool ok = false;
        Keyframe kf = kfModel->getKeyframe(pos, &ok);
        if (!ok) continue;
        QVariantMap m;
        m[QStringLiteral("frame")] = pos.frames(fps);
        m[QStringLiteral("type")] = keyframeTypeName(static_cast<int>(kf.second));
        m[QStringLiteral("value")] = kfModel->getInterpolatedValue(pos).toString();
        result.append(m);
    }
    return result;
}

bool ScriptApi::scriptAddEffectKeyframe(int clipId, int effectIndex, int frame, double normalizedValue, int keyframeType)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto listModel = getEffectKeyframeModelAt(stack, effectIndex);
    if (!listModel) return false;

    if (keyframeType >= 0) {
        double fps = pCore->getCurrentFps();
        return listModel->addKeyframe(GenTime(frame, fps), static_cast<KeyframeType::KeyframeEnum>(keyframeType));
    }
    return listModel->addKeyframe(frame, normalizedValue);
}

bool ScriptApi::scriptRemoveEffectKeyframe(int clipId, int effectIndex, int frame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto listModel = getEffectKeyframeModelAt(stack, effectIndex);
    if (!listModel) return false;

    double fps = pCore->getCurrentFps();
    return listModel->removeKeyframe(GenTime(frame, fps));
}

bool ScriptApi::scriptUpdateEffectKeyframe(int clipId, int effectIndex, int oldFrame, int newFrame, double normalizedValue)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto listModel = getEffectKeyframeModelAt(stack, effectIndex);
    if (!listModel) return false;

    double fps = pCore->getCurrentFps();
    QVariant val = (normalizedValue >= 0) ? QVariant(normalizedValue) : QVariant();
    return listModel->updateKeyframe(GenTime(oldFrame, fps), GenTime(newFrame, fps), val);
}

QVariantList ScriptApi::scriptGetEffectKeyframesByParam(int clipId, const QString &effectId, const QString &paramName)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return {};
    if (!timeline->model()->isClip(clipId)) return {};

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto [listModel, kfModel] = getEffectKeyframeByParam(stack, effectId, paramName);
    if (!kfModel) return {};

    double fps = pCore->getCurrentFps();
    QList<GenTime> positions = kfModel->getKeyframePos();
    QVariantList result;
    for (const GenTime &pos : positions) {
        bool ok = false;
        Keyframe kf = kfModel->getKeyframe(pos, &ok);
        if (!ok) continue;
        QVariantMap m;
        m[QStringLiteral("frame")] = pos.frames(fps);
        m[QStringLiteral("type")] = keyframeTypeName(static_cast<int>(kf.second));
        m[QStringLiteral("value")] = kfModel->getInterpolatedValue(pos).toString();
        result.append(m);
    }
    return result;
}

bool ScriptApi::scriptAddEffectKeyframeByParam(int clipId, const QString &effectId, const QString &paramName, int frame, const QString &value, int keyframeType)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto [listModel, kfModel] = getEffectKeyframeByParam(stack, effectId, paramName);
    if (!kfModel || !listModel) return false;

    ScriptMacro macro(m_win, i18n("Add keyframe"));
    double fps = pCore->getCurrentFps();
    GenTime pos(frame, fps);
    auto type = (keyframeType >= 0) ? static_cast<KeyframeType::KeyframeEnum>(keyframeType) : KeyframeType::Linear;
    if (!listModel->addKeyframe(pos, type)) return false;
    if (!value.isEmpty()) {
        kfModel->updateKeyframe(pos, QVariant(value), true);
    }
    return true;
}

bool ScriptApi::scriptRemoveEffectKeyframeByParam(int clipId, const QString &effectId, const QString &paramName, int frame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    auto [listModel, kfModel] = getEffectKeyframeByParam(stack, effectId, paramName);
    if (!kfModel || !listModel) return false;

    double fps = pCore->getCurrentFps();
    return listModel->removeKeyframe(GenTime(frame, fps));
}

bool ScriptApi::scriptEnableTimeRemap(int clipId, bool enable)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;
    const bool done = timeline->model()->requestClipTimeRemap(clipId, enable);
    pCore->timeRemapWidget()->reloadFromClip(clipId);
    return done;
}

QVariantMap ScriptApi::scriptGetTimeRemap(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return {};
    if (!timeline->model()->isClip(clipId)) return {};

    auto clip = timeline->model()->getClipPtr(clipId);
    if (!clip) return {};

    QVariantMap result;
    result[QStringLiteral("enabled")] = clip->hasTimeRemap();

    if (clip->hasTimeRemap()) {
        QMap<QString, QString> vals = clip->getRemapValues();
        result[QStringLiteral("time_map")] = vals.value(QStringLiteral("time_map"));
        result[QStringLiteral("pitch")] = vals.value(QStringLiteral("pitch"), QStringLiteral("0")).toInt();
        result[QStringLiteral("image_mode")] = vals.value(QStringLiteral("image_mode"), QStringLiteral("nearest"));
    }
    return result;
}

bool ScriptApi::scriptSetTimeRemap(int clipId, const QString &timeMap, int pitch, const QString &imageMode)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto clip = timeline->model()->getClipPtr(clipId);
    if (!clip || !clip->hasTimeRemap()) return false;

    const QMap<QString, QString> oldVals = clip->getRemapValues();
    QMap<QString, QString> newVals = oldVals;
    if (!timeMap.isEmpty()) newVals[QStringLiteral("time_map")] = timeMap;
    newVals[QStringLiteral("pitch")] = QString::number(pitch);
    if (!imageMode.isEmpty()) newVals[QStringLiteral("image_mode")] = imageMode;
    auto model = timeline->model();
    auto apply = [model, clipId](const QMap<QString, QString> &vals) {
        if (!model->isClip(clipId)) return false;
        auto c = model->getClipPtr(clipId);
        for (auto it = vals.constBegin(); it != vals.constEnd(); ++it) {
            if (it.key() == QLatin1String("time_map") || it.key() == QLatin1String("pitch") || it.key() == QLatin1String("image_mode")) {
                c->setRemapValue(it.key(), it.value());
            }
        }
        pCore->timeRemapWidget()->reloadFromClip(clipId); // the Time Remapping panel shows the new values
        return true;
    };
    Fun undo = [apply, oldVals]() { return apply(oldVals); };
    Fun redo = [apply, newVals]() { return apply(newVals); };
    redo();
    pCore->pushUndo(undo, redo, i18n("Edit time remap"));
    return true;
}

QVariantList ScriptApi::scriptGetClipTransformKeyframes(int clipId)
{
    QVariantList result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;
    if (!timeline->model()->isClip(clipId)) return result;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack || !stack->hasFilter(QStringLiteral("qtblend"))) return result;
    auto asset = stack->getAssetModelById(QStringLiteral("qtblend"));
    if (!asset) return result;

    // The rect param by name: getKeyModel() without an index takes the first animated param of an unordered map,
    // which with qtblend v3 is sometimes rotate_anchor ("0.5 0.5")
    auto kfModelList = asset->getKeyframeModel();
    if (!kfModelList) return result;
    const QModelIndex rectIndex = asset->getParamIndexFromName(QStringLiteral("rect"));
    if (!rectIndex.isValid()) return result;
    auto *kfModel = kfModelList->getKeyModel(QPersistentModelIndex(rectIndex));
    if (!kfModel) return result;

    for (int i = 0; i < kfModel->rowCount(); ++i) {
        QModelIndex idx = kfModel->index(i, 0);
        QVariantMap kf;
        kf[QStringLiteral("frame")] = kfModel->data(idx, Qt::UserRole);    // FrameRole
        kf[QStringLiteral("value")] = kfModel->data(idx, Qt::DisplayRole); // ValueRole
        result.append(kf);
    }
    return result;
}

bool ScriptApi::scriptSetClipTransform(int clipId, int frame, int x, int y, int width, int height, double opacity)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;
    ScriptMacro macro(m_win, i18n("Set clip transform"));
    // Ensure qtblend effect exists
    if (!stack->hasFilter(QStringLiteral("qtblend"))) {
        stack->appendEffect(QStringLiteral("qtblend"), false);
    }
    auto asset = stack->getAssetModelById(QStringLiteral("qtblend"));
    if (!asset) return false;

    // Build rect value in animation format: "frame=x y w h opacity"
    // where opacity is 0-100 (percentage)
    int intOpacity = qBound(0, static_cast<int>(opacity * 100.0), 100);
    QString newKf = QStringLiteral("%1=%2 %3 %4 %5 %6").arg(frame).arg(x).arg(y).arg(width).arg(height).arg(intOpacity);

    // Read existing rect value and merge keyframes
    QString existingValue;
    for (int i = 0; i < asset->rowCount(); ++i) {
        QModelIndex idx = asset->index(i, 0);
        QString paramName = asset->data(idx, AssetParameterModel::NameRole).toString();
        if (paramName == QLatin1String("rect")) {
            existingValue = asset->data(idx, AssetParameterModel::ValueRole).toString();
            break;
        }
    }

    // Parse existing keyframes into a map (frame -> "x y w h op")
    QMap<int, QString> keyframes;
    if (!existingValue.isEmpty() && existingValue.contains(QLatin1Char('='))) {
        const QStringList parts = existingValue.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const QString &part : parts) {
            int eqPos = part.indexOf(QLatin1Char('='));
            if (eqPos > 0) {
                bool ok;
                int kfFrame = part.left(eqPos).toInt(&ok);
                if (ok) {
                    keyframes[kfFrame] = part.mid(eqPos + 1);
                }
            }
        }
    }

    // Insert/update the new keyframe
    keyframes[frame] = QStringLiteral("%1 %2 %3 %4 %5").arg(x).arg(y).arg(width).arg(height).arg(intOpacity);

    // Build combined animation string sorted by frame
    QStringList result;
    for (auto it = keyframes.constBegin(); it != keyframes.constEnd(); ++it) {
        result.append(QStringLiteral("%1=%2").arg(it.key()).arg(it.value()));
    }
    QString rectValue = result.join(QLatin1Char(';'));

    // Set the combined animation value
    return scriptSetParamUndoable(asset, QStringLiteral("rect"), rectValue, i18n("Set clip transform"));
}

bool ScriptApi::scriptRemoveClipTransformKeyframe(int clipId, int frame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack || !stack->hasFilter(QStringLiteral("qtblend"))) return false;
    auto asset = stack->getAssetModelById(QStringLiteral("qtblend"));
    if (!asset) return false;

    auto kfModelList = asset->getKeyframeModel();
    if (!kfModelList) return false;

    GenTime pos(frame, pCore->getCurrentFps());
    return kfModelList->removeKeyframe(pos);
}
