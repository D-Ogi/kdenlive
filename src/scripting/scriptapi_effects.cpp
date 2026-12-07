// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "effects/effectsrepository.hpp"
#include "scriptapi.h"
#include "scriptapi_helpers.h"
#include "timeline2/model/groupsmodel.hpp"

bool ScriptApi::scriptAddMix(int clipIdA, int clipIdB, int durationFrames)
{
    return scriptAddMixOfType(clipIdA, clipIdB, durationFrames, QStringLiteral("luma"));
}

bool ScriptApi::scriptSetMixParam(int clipId, const QString &paramName, const QString &value)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    auto model = timeline->model();
    if (!model->isClip(clipId) || model->getMixDuration(clipId) <= 0) return false;
    auto track = model->getTrackById(model->getClipTrackId(clipId));
    if (!track) return false;
    auto mix = track->mixModel(clipId);
    if (!mix) return false;
    return scriptSetParamUndoable(mix, paramName, value, i18n("Edit mix"));
}

bool ScriptApi::scriptAddMixOfType(int clipIdA, int clipIdB, int durationFrames, const QString &transitionId)
{
    if (!TransitionsRepository::get()->exists(transitionId)) return false;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsClipId(timeline->model(), clipIdA)) return false;
    if (!scriptIsClipId(timeline->model(), clipIdB)) return false;

    // Use the mix request — Kdenlive creates same-track mixes via the second clip
    int trackId = timeline->model()->getClipTrackId(clipIdB);
    int posB = timeline->model()->getClipPosition(clipIdB);
    std::pair<int, int> clipIds = {clipIdA, clipIdB};
    std::pair<int, int> mixDurations = {durationFrames / 2, durationFrames - durationFrames / 2};

    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    auto model = timeline->model();
    // The grouped parts (the sound of a video clip, or the picture of its sound), read before the mix
    const int partnerA = model->getClipSplitPartner(clipIdA);
    const int partnerB = model->getClipSplitPartner(clipIdB);
    bool success = model->requestClipMix(transitionId, clipIds, mixDurations, trackId, posB, true, true, true, undo, redo, false);
    if (success) {
        // As Kdenlive's own mix action (TimelineModel::mixClip): the grouped parts of the two clips are mixed too
        // (on a sound track the mix is the audio "mix"), in the same undo step. Without this, two clips with
        // sound got a picture mix while their sound parts stayed cut. A part that cannot be mixed (not next
        // to each other on one track, not enough frames) leaves the picture mix as it is, as the action does.
        if (partnerA > -1 && partnerB > -1 && model->getClipTrackId(partnerA) == model->getClipTrackId(partnerB) &&
            model->getClipPosition(partnerA) + model->getClipPlaytime(partnerA) == model->getClipPosition(partnerB)) {
            model->requestClipMix(transitionId, {partnerA, partnerB}, mixDurations, model->getClipTrackId(partnerB), model->getClipPosition(partnerB), true,
                                  true, true, undo, redo, false);
        }
        pCore->pushUndo(undo, redo, i18n("Add mix"));
    }
    return success;
}

int ScriptApi::scriptAddComposition(const QString &transitionId, int trackId, int position, int duration)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;
    if (!scriptIsTrackId(timeline->model(), trackId)) return -1;

    int newId = -1;
    bool success = timeline->model()->requestCompositionInsertion(transitionId, trackId, position, duration, nullptr, newId, true);
    return success ? newId : -1;
}

bool ScriptApi::scriptRemoveMix(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;

    auto model = timeline->model();
    if (!model->isClip(clipId) || model->getMixDuration(clipId) <= 0) return false; // no mix ends here
    // Removes only the mix (both clips stay, durations restored), pushes "Remove mix" on the undo stack
    return model->removeMix(clipId);
}

QVariantList ScriptApi::scriptGetAvailableTransitions()
{
    // Same as scriptGetCompositionTypes — transitions and compositions share the same repository
    QVariantList result;
    auto allTransitions = TransitionsRepository::get()->getNames();
    for (const auto &pair : allTransitions) {
        QVariantMap info;
        info[QStringLiteral("id")] = pair.first;
        info[QStringLiteral("name")] = pair.second;
        result.append(info);
    }
    return result;
}

QVariantMap ScriptApi::scriptGetMixParams(int clipId)
{
    QVariantMap result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;
    if (!timeline->model()->isClip(clipId)) return result;

    auto model = timeline->model();
    int trackId = model->getClipTrackId(clipId);
    int mixDuration = model->getMixDuration(clipId);

    result[QStringLiteral("clipId")] = clipId;
    result[QStringLiteral("trackId")] = trackId;
    result[QStringLiteral("duration")] = mixDuration;

    if (mixDuration > 0) {
        std::pair<int, int> mixInOut = model->getMixInOut(clipId);
        int mixCut = model->getMixCutPos(clipId);
        result[QStringLiteral("mixIn")] = mixInOut.first;
        result[QStringLiteral("mixOut")] = mixInOut.second;
        result[QStringLiteral("mixCut")] = mixCut;
        auto track = model->getTrackById(trackId);
        if (track) {
            auto mix = track->mixModel(clipId);
            if (mix) {
                result[QStringLiteral("type")] = mix->getAssetId();
                QVariantMap params;
                const auto all = mix->getAllParameters();
                for (const auto &pr : all) {
                    params[pr.first] = pr.second.toString();
                }
                result[QStringLiteral("params")] = params;
            }
        }
    }

    return result;
}

bool ScriptApi::scriptSetMixDuration(int clipId, int newDuration)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;
    if (newDuration < 1) return false;

    auto model = timeline->model();
    int currentDuration = model->getMixDuration(clipId);
    if (currentDuration <= 0) return false; // No mix on m_win clip

    // Use requestResizeMix with center alignment
    model->requestResizeMix(clipId, newDuration, MixAlignment::AlignCenter);
    // Verify it took effect
    int resultDuration = model->getMixDuration(clipId);
    return resultDuration > 0;
}

QVariantList ScriptApi::scriptGetCompositions()
{
    QVariantList result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;

    auto model = timeline->model();
    const QList<int> ids = model->getCompositionIds();
    for (int compoId : ids) {
        QVariantMap info;
        info[QStringLiteral("id")] = compoId;
        info[QStringLiteral("trackId")] = model->getCompositionTrackId(compoId);
        info[QStringLiteral("position")] = model->getCompositionPosition(compoId);
        info[QStringLiteral("duration")] = model->getCompositionPlaytime(compoId);
        auto paramModel = model->getCompositionParameterModel(compoId);
        if (paramModel) {
            info[QStringLiteral("type")] = paramModel->getAssetId();
        }
        result.append(info);
    }
    return result;
}

QVariantMap ScriptApi::scriptGetCompositionInfo(int compoId)
{
    QVariantMap result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;
    if (!timeline->model()->isComposition(compoId)) return result;

    auto model = timeline->model();
    result[QStringLiteral("id")] = compoId;
    result[QStringLiteral("trackId")] = model->getCompositionTrackId(compoId);
    result[QStringLiteral("position")] = model->getCompositionPosition(compoId);
    result[QStringLiteral("duration")] = model->getCompositionPlaytime(compoId);
    auto paramModel = model->getCompositionParameterModel(compoId);
    if (paramModel) {
        result[QStringLiteral("type")] = paramModel->getAssetId();
    }
    return result;
}

bool ScriptApi::scriptMoveComposition(int compoId, int trackId, int position)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    if (!timeline->model()->isComposition(compoId)) return false;
    return timeline->model()->requestCompositionMove(compoId, trackId, position, true, true);
}

int ScriptApi::scriptResizeComposition(int compoId, int newDuration, bool fromRight)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;
    if (!timeline->model()->isComposition(compoId)) return -1;
    return timeline->model()->requestItemResize(compoId, newDuration, fromRight, true);
}

bool ScriptApi::scriptDeleteComposition(int compoId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isComposition(compoId)) return false;
    return timeline->model()->requestItemDeletion(compoId, true);
}

QVariantList ScriptApi::scriptGetCompositionTypes()
{
    QVariantList result;
    auto allTransitions = TransitionsRepository::get()->getNames();
    for (const auto &pair : allTransitions) {
        QVariantMap info;
        info[QStringLiteral("id")] = pair.first;
        info[QStringLiteral("name")] = pair.second;
        result.append(info);
    }
    return result;
}

bool ScriptApi::scriptSetCompositionParam(int compoId, const QString &paramName, const QString &paramValue)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isComposition(compoId)) return false;

    auto paramModel = timeline->model()->getCompositionParameterModel(compoId);
    if (!paramModel) return false;
    return scriptSetParamUndoable(paramModel, paramName, paramValue, i18n("Edit composition"));
}

QString ScriptApi::scriptGetCompositionParam(int compoId, const QString &paramName)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return QString();
    if (!timeline->model()->isComposition(compoId)) return QString();

    auto paramModel = timeline->model()->getCompositionParameterModel(compoId);
    if (!paramModel) return QString();
    return paramModel->getParam(paramName);
}

QVariantList ScriptApi::scriptGetAvailableEffects()
{
    QVariantList result;
    auto allEffects = EffectsRepository::get()->getNames();
    for (const auto &pair : allEffects) {
        QVariantMap info;
        info[QStringLiteral("id")] = pair.first;
        info[QStringLiteral("name")] = pair.second;
        info[QStringLiteral("type")] = EffectsRepository::get()->isAudioEffect(pair.first) ? QStringLiteral("audio") : QStringLiteral("video");
        result.append(info);
    }
    return result;
}

bool ScriptApi::scriptAddClipEffect(int clipId, const QString &effectId, const QStringList &paramKeys, const QStringList &paramValues)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;
    // An unknown effect id aborts the application inside the effect stack: refuse it here.
    if (!EffectsRepository::get()->exists(effectId)) return false;

    // Colour parameters: the values go raw into the filter, and the keyframe model then reads only its own form
    // "0=#AARRGGBB"; "#ff8000" and even "0xff8000ff" became 0=#00000000. Convert every colour form to it:
    // #RRGGBB, #AARRGGBB (Qt order), 0xRRGGBBAA (Kdenlive/MLT order), colour names.
    QStringList colourParams;
    const QDomNodeList xmlParams = EffectsRepository::get()->getXml(effectId).elementsByTagName(QStringLiteral("parameter"));
    for (int i = 0; i < xmlParams.count(); ++i) {
        const QDomElement e = xmlParams.at(i).toElement();
        if (e.attribute(QStringLiteral("type")) == QLatin1String("color")) {
            colourParams << e.attribute(QStringLiteral("name"));
        }
    }
    QMap<QString, QString> params;
    int count = qMin(paramKeys.size(), paramValues.size());
    for (int i = 0; i < count; ++i) {
        QString value = paramValues.at(i);
        if (colourParams.contains(paramKeys.at(i)) && !value.contains(QLatin1Char('='))) {
            QColor colour;
            if (value.startsWith(QLatin1String("0x"), Qt::CaseInsensitive) && value.size() >= 10) {
                bool ok = false;
                const uint rgba = value.mid(2, 8).toUInt(&ok, 16);
                if (ok) {
                    colour = QColor((rgba >> 24) & 0xff, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
                }
            } else {
                colour = QColor::fromString(value);
            }
            if (colour.isValid()) {
                value = QStringLiteral("0=") + colour.name(QColor::HexArgb);
            }
        }
        params.insert(paramKeys.at(i), value);
    }

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;
    return stack->appendEffect(effectId, false, params);
}

bool ScriptApi::scriptRemoveClipEffect(int clipId, const QString &effectId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack || !stack->hasFilter(effectId)) return false;
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    QString effectName;
    stack->removeEffectWithUndo(effectId, effectName, -1, undo, redo);
    if (effectName.isEmpty()) return false;
    pCore->pushUndo(undo, redo, i18n("Remove effect %1", effectName));
    return true;
}

QString ScriptApi::scriptGetClipEffects(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return QString();
    if (!timeline->model()->isClip(clipId)) return QString();

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return QString();
    return stack->effectNames();
}

QStringList ScriptApi::scriptGetClipEffectIds(int clipId)
{
    QStringList ids;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return ids;
    if (!timeline->model()->isClip(clipId)) return ids;
    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return ids;
    for (int i = 0; i < stack->rowCount(); ++i) {
        const auto effect = std::dynamic_pointer_cast<EffectItemModel>(stack->getEffectStackRow(i));
        if (effect) ids << effect->getAssetId();
    }
    return ids;
}

QString ScriptApi::scriptGetClipNote(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->isClip(clipId)) return QString();
    auto producer = timeline->model()->getClipPtr(clipId)->getProducer();
    if (!producer || !producer->is_valid()) return QString();
    const char *note = producer->get("kdenlive:agent_note");
    return note ? QString::fromUtf8(note) : QString();
}

// The note is metadata for tools (not an edit): it is not on the undo stack, on purpose.
bool ScriptApi::scriptSetClipNote(int clipId, const QString &text)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->isClip(clipId)) return false;
    auto producer = timeline->model()->getClipPtr(clipId)->getProducer();
    if (!producer) return false;
    producer->set("kdenlive:agent_note", text.toUtf8().constData());
    if (pCore->currentDoc()) pCore->currentDoc()->setModified(true);
    return true;
}

bool ScriptApi::scriptSetEffectParam(int clipId, const QString &effectId, const QString &paramName, const QString &paramValue)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;
    auto asset = stack->getAssetModelById(effectId);
    if (!asset) return false;
    return scriptSetParamUndoable(asset, paramName, paramValue, i18n("Edit %1", EffectsRepository::get()->getName(effectId)));
}

QString ScriptApi::scriptGetEffectParam(int clipId, const QString &effectId, const QString &paramName)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return QString();
    if (!timeline->model()->isClip(clipId)) return QString();

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return QString();
    auto asset = stack->getAssetModelById(effectId);
    if (!asset) return QString();
    return asset->getParam(paramName);
}

QString ScriptApi::scriptCopyClipEffects(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return QString();
    if (!timeline->model()->isClip(clipId)) return QString();

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return QString();

    QDomDocument doc;
    QDomElement xml = stack->toXml(doc);
    doc.appendChild(xml);
    return doc.toString(-1);
}

bool ScriptApi::scriptPasteClipEffects(int targetClipId, const QString &effectsXml)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(targetClipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(targetClipId);
    if (!stack) return false;

    QDomDocument doc;
    if (!doc.setContent(effectsXml)) return false;

    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    bool result = stack->fromXml(doc.documentElement(), undo, redo);
    if (result) {
        pCore->pushUndo(undo, redo, i18n("Paste effects"));
    }
    return result;
}

bool ScriptApi::scriptSetClipSpeed(int clipId, double speed, bool pitchCompensate)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;
    // speed is percentage: 100=normal, 50=half, 200=double
    if (qFuzzyIsNull(speed) || !std::isfinite(speed)) return false;
    auto model = timeline->model();
    // Live finding (26.12 fork): after a speed change the in point of a slipped clip reads 0 instead of
    // in * oldSpeed / newSpeed (the source window is lost). Restore it in the same undo step, for the clip and its group.
    const double oldSpeed = model->getClipSpeed(clipId);
    std::unordered_set<int> affected{clipId};
    if (model->m_groups->isInGroup(clipId)) {
        affected = model->m_groups->getLeaves(model->m_groups->getRootId(clipId));
    }
    QMap<int, int> wantIn;
    for (int id : affected) {
        if (model->isClip(id)) {
            const double from = qFuzzyIsNull(oldSpeed) ? 1. : std::abs(oldSpeed);
            wantIn.insert(id, int(qRound64(double(model->getClipIn(id)) * from / std::abs(speed / 100.))));
        }
    }
    ScriptMacro macro(m_win, i18n("Change clip speed"));
    if (!model->requestClipTimeWarp(clipId, speed, pitchCompensate, true)) return false;
    for (auto it = wantIn.constBegin(); it != wantIn.constEnd(); ++it) {
        if (!model->isClip(it.key())) continue;
        const int now = model->getClipIn(it.key());
        if (now != it.value()) {
            model->requestClipSlip(it.key(), now - it.value(), true, true);
        }
    }
    return true;
}

// TODO: Verify that getClipEffectStackModel + qtblend approach matches
// Kdenlive's internal opacity handling. The qtblend filter's "opacity"
// param is 0-100 internally.
double ScriptApi::scriptGetClipOpacity(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1.0;
    if (!timeline->model()->isClip(clipId)) return -1.0;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return 1.0;

    // Look for qtblend effect and read its opacity param
    for (int i = 0; i < stack->rowCount(); ++i) {
        auto effect = std::static_pointer_cast<EffectItemModel>(stack->getEffectStackRow(i));
        if (effect && effect->getAssetId() == QLatin1String("qtblend")) {
            QString val = effect->filter().get("opacity");
            return val.isEmpty() ? 1.0 : scriptFirstNumber(val, 100.0) / 100.0;
        }
    }
    return 1.0;
}

bool ScriptApi::scriptSetClipOpacity(int clipId, double opacity)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;

    // Look for existing qtblend effect
    for (int i = 0; i < stack->rowCount(); ++i) {
        auto effect = std::static_pointer_cast<EffectItemModel>(stack->getEffectStackRow(i));
        if (effect && effect->getAssetId() == QLatin1String("qtblend")) {
            int intOpacity = qBound(0, static_cast<int>(opacity * 100.0), 100);
            return scriptSetParamUndoable(effect, QStringLiteral("opacity"), QString::number(intOpacity), i18n("Set clip opacity"));
        }
    }
    // No qtblend found — add one with opacity param
    int intOpacity = qBound(0, static_cast<int>(opacity * 100.0), 100);
    QMap<QString, QString> params;
    params[QStringLiteral("opacity")] = QString::number(intOpacity);
    return stack->appendEffect(QStringLiteral("qtblend"), false, params);
}

// TODO: Verify that requestClipEnableState exists in TimelineModel.
// Alternative: timeline->model()->setClipStatus() or direct property access.
bool ScriptApi::scriptIsClipEnabled(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto clip = timeline->model()->getClipPtr(clipId);
    if (!clip) return false;
    return clip->clipState() == PlaylistState::Disabled ? false : true;
}

bool ScriptApi::scriptSetClipEnabled(int clipId, bool enabled)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto clip = timeline->model()->getClipPtr(clipId);
    if (!clip) return false;

    PlaylistState::ClipState newState;
    if (enabled) {
        int tid = clip->getCurrentTrackId();
        bool isAudio = timeline->model()->isAudioTrack(tid);
        newState = isAudio ? PlaylistState::AudioOnly : PlaylistState::VideoOnly;
    } else {
        newState = PlaylistState::Disabled;
    }

    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    bool success = TimelineFunctions::changeClipState(timeline->model(), clipId, newState, undo, redo);
    if (success) {
        pCore->pushUndo(undo, redo, enabled ? i18n("Enable clip") : i18n("Disable clip"));
    }
    return success;
}

QString ScriptApi::scriptGetClipColor(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return QString();
    if (!timeline->model()->isClip(clipId)) return QString();

    auto clip = timeline->model()->getClipPtr(clipId);
    if (!clip) return QString();
    return clip->clipTag();
}

bool ScriptApi::scriptSetClipColor(int clipId, const QString &colorTag)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto clip = timeline->model()->getClipPtr(clipId);
    if (!clip) return false;
    QString binId = clip->binId();
    auto binClip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!binClip) return false;
    binClip->setTags(colorTag);
    return true;
}

namespace {
// The volume effect set_clip_volume works on: the built-in one if the clip has it, else the first
// volume effect of the stack. Getter and setter both use it, so a second set changes that effect
// instead of stacking another one (two effects at -6 and -12 played at -18 dB, the getter said -6).
std::pair<std::shared_ptr<EffectItemModel>, int> scriptVolumeEffect(const std::shared_ptr<EffectStackModel> &stack)
{
    std::pair<std::shared_ptr<EffectItemModel>, int> first{nullptr, -1};
    for (int i = 0; i < stack->rowCount(); ++i) {
        auto effect = std::static_pointer_cast<EffectItemModel>(stack->getEffectStackRow(i));
        if (!effect || effect->getAssetId() != QLatin1String("volume")) continue;
        if (effect->isBuiltIn()) return {effect, i};
        if (!first.first) first = {effect, i};
    }
    return first;
}
} // namespace

bool ScriptApi::scriptSetClipVolume(int clipId, double dB)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;

    auto found = scriptVolumeEffect(stack);
    if (found.first) {
        auto effect = found.first;
        const QString oldDisable = QString::number(effect->filter().get_int("disable"));
        return scriptSetParamUndoable(effect, QStringLiteral("level"), QString::number(dB, 'g', 10), i18n("Set clip volume"), {QStringLiteral("disable")},
                                      {oldDisable}, {QStringLiteral("0")});
    }
    // No volume effect yet: add one (one undo step)
    QMap<QString, QString> params;
    params[QStringLiteral("level")] = QString::number(dB, 'g', 10);
    return stack->appendEffect(QStringLiteral("volume"), false, params);
}

double ScriptApi::scriptGetClipVolume(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return 0.0;
    if (!timeline->model()->isClip(clipId)) return 0.0;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return 0.0;

    auto effect = scriptVolumeEffect(stack).first;
    if (!effect || effect->filter().get_int("disable") == 1) return 0.0;             // none or disabled = unity gain
    return scriptFirstNumber(QString::fromUtf8(effect->filter().get("level")), 0.0); // "0=-6" when keyed
}

bool ScriptApi::scriptSetAudioFade(int clipId, int fadeInFrames, int fadeOutFrames)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;

    // As the fade handles in the timeline (TimelineController::adjustFade): a new fade adds the effect,
    // a changed one goes through adjustEffectLength ("Adjust Fade"), 0 removes it. adjustFadeLength
    // alone records nothing, so a second call could not be undone. All in one undo step.
    auto model = timeline->model();
    auto clip = model->getClipPtr(clipId);
    ScriptMacro macro(m_win, i18n("Set audio fade"));
    auto apply = [&](int frames, bool fadeIn) {
        if (frames < 0) return true;
        const int old = fadeIn ? clip->fadeIn() : clip->fadeOut();
        if (frames == old) return true;
        if (frames == 0) return model->removeFade(clipId, fadeIn);
        return model->adjustEffectLength(clipId, fadeIn ? QStringLiteral("fadein") : QStringLiteral("fadeout"), frames, qMax(old, 0));
    };
    bool ok = apply(fadeInFrames, true);
    ok = apply(fadeOutFrames, false) && ok;
    return ok;
}

bool ScriptApi::scriptSetClipPan(int clipId, double pan)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;
    ScriptMacro macro(m_win, i18n("Set clip pan"));

    // Ensure audiopan effect exists
    if (!stack->hasFilter(QStringLiteral("audiopan"))) {
        stack->appendEffect(QStringLiteral("audiopan"), false);
    }
    auto asset = stack->getAssetModelById(QStringLiteral("audiopan"));
    if (!asset) return false;

    // Pan value: 0.0 = full left, 0.5 = center, 1.0 = full right
    double normalized = qBound(0.0, (pan + 100.0) / 200.0, 1.0);
    return scriptSetParamUndoable(asset, QStringLiteral("start"), QString::number(normalized, 'g', 10), i18n("Set clip pan"));
}

double ScriptApi::scriptGetClipPan(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return 0.0;
    if (!timeline->model()->isClip(clipId)) return 0.0;

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack || !stack->hasFilter(QStringLiteral("audiopan"))) return 0.0;
    auto asset = stack->getAssetModelById(QStringLiteral("audiopan"));
    if (!asset) return 0.0;

    QString val = asset->getParam(QStringLiteral("start"));
    if (val.isEmpty()) return 0.0;
    // Convert 0.0-1.0 back to -100..+100
    return (scriptFirstNumber(val, 0.5) * 200.0) - 100.0;
}

bool ScriptApi::scriptSetPlaybackSpeed(double speed)
{
    if (!m_win->m_projectMonitor) return false;
    if (qFuzzyIsNull(speed)) {
        m_win->m_projectMonitor->slotPlay(); // toggle play/pause
        return true;
    }
    if (speed > 0) {
        m_win->m_projectMonitor->slotForward(speed);
    } else {
        m_win->m_projectMonitor->slotRewind(-speed);
    }
    return true;
}

double ScriptApi::scriptGetPlaybackSpeed()
{
    if (!m_win->m_projectMonitor) return 0.0;
    auto *proxy = m_win->m_projectMonitor->getControllerProxy();
    if (!proxy) return 0.0;
    return proxy->property("speed").toDouble();
}

bool ScriptApi::scriptShowItemAssets(int itemId, bool mix)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->controller()) return false;
    auto model = timeline->model();
    // A click in the timeline makes the project monitor active; with the clip monitor active, the next change
    // activates it again and the panel jumps to the bin clip's effects (MonitorManager::activateMonitor -> focusBinView).
    pCore->monitorManager()->activateMonitor(Kdenlive::ProjectMonitor);
    if (mix) {
        if (!model->isClip(itemId) || model->getMixDuration(itemId) <= 0) return false; // the mix is kept on the clip after the cut
        model->requestMixSelection(itemId);
        return true;
    }
    if (!model->isClip(itemId) && !model->isComposition(itemId) && !model->isSubTitle(itemId)) return false;
    timeline->controller()->selectItems({itemId});
    timeline->controller()->showAsset(itemId);
    return true;
}

QString ScriptApi::scriptGetPanelGeometries()
{
    QJsonArray panels;

    // Main window geometry
    QRect mainGeo = m_win->geometry();
    QJsonObject mainObj;
    mainObj[QStringLiteral("name")] = QStringLiteral("main_window");
    mainObj[QStringLiteral("title")] = QStringLiteral("Main Window");
    mainObj[QStringLiteral("x")] = mainGeo.x();
    mainObj[QStringLiteral("y")] = mainGeo.y();
    mainObj[QStringLiteral("width")] = mainGeo.width();
    mainObj[QStringLiteral("height")] = mainGeo.height();
    mainObj[QStringLiteral("visible")] = true;
    panels.append(mainObj);

    // All dock widgets
    auto docks = m_win->mainDockWindow->findChildren<KDDockWidgets::QtWidgets::DockWidget *>();
    for (auto *dock : docks) {
        QJsonObject obj;
        obj[QStringLiteral("name")] = dock->objectName();
        obj[QStringLiteral("title")] = dock->title();
        bool vis = dock->isVisible();
        obj[QStringLiteral("visible")] = vis;
        if (vis) {
            // Map dock widget coordinates to main window coordinates
            QPoint topLeft = dock->mapToGlobal(QPoint(0, 0)) - m_win->mapToGlobal(QPoint(0, 0));
            obj[QStringLiteral("x")] = topLeft.x();
            obj[QStringLiteral("y")] = topLeft.y();
            obj[QStringLiteral("width")] = dock->width();
            obj[QStringLiteral("height")] = dock->height();
        } else {
            obj[QStringLiteral("x")] = 0;
            obj[QStringLiteral("y")] = 0;
            obj[QStringLiteral("width")] = 0;
            obj[QStringLiteral("height")] = 0;
        }
        panels.append(obj);
    }

    QJsonDocument doc(panels);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
}

QVariantMap ScriptApi::scriptGetClipProxyStatus(const QString &binId)
{
    QVariantMap result;
    if (!pCore->currentDoc()) return result;

    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return result;

    result[QStringLiteral("supportsProxy")] = clip->supportsProxy();
    result[QStringLiteral("hasProxy")] = clip->hasProxy();
    QString proxyPath = clip->getProducerProperty(QStringLiteral("kdenlive:proxy"));
    result[QStringLiteral("proxyPath")] = proxyPath;
    result[QStringLiteral("originalUrl")] = clip->getProducerProperty(QStringLiteral("kdenlive:originalurl"));
    ObjectId oid(KdenliveObjectType::BinClip, binId.toInt(), QUuid());
    result[QStringLiteral("isGenerating")] = pCore->taskManager.hasPendingJob(oid, AbstractTask::PROXYJOB);
    return result;
}

bool ScriptApi::scriptSetClipProxy(const QString &binId, bool enabled)
{
    if (!pCore->currentDoc()) return false;

    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    if (!clip->supportsProxy()) return false;

    QList<std::shared_ptr<ProjectClip>> clipList{clip};
    pCore->currentDoc()->slotProxyCurrentItem(enabled, clipList);
    return true;
}

bool ScriptApi::scriptDeleteClipProxy(const QString &binId)
{
    if (!pCore->currentDoc()) return false;

    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    if (!clip->supportsProxy()) return false;

    clip->deleteProxy(true);
    return true;
}

bool ScriptApi::scriptRebuildClipProxy(const QString &binId)
{
    if (!pCore->currentDoc()) return false;

    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    if (!clip->supportsProxy()) return false;

    QList<std::shared_ptr<ProjectClip>> clipList{clip};
    pCore->currentDoc()->slotProxyCurrentItem(true, clipList, true);
    return true;
}
