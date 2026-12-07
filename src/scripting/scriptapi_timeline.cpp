// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scriptapi.h"
#include "scriptapi_helpers.h"
#include "timeline2/model/groupsmodel.hpp"

namespace {
// A colour clip's path is its MLT resource made absolute against the project folder ("<folder>/0x112233ff"):
// give the resource itself, which is the colour.
QString scriptClipUrl(const std::shared_ptr<ProjectClip> &clip)
{
    if (clip->clipType() == ClipType::Color) {
        return clip->getProducerProperty(QStringLiteral("resource"));
    }
    return clip->clipUrl();
}
} // namespace

int ScriptApi::scriptCopyClips()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return -1;
    // Own buffer: an agent must not overwrite what the user has on the system clipboard.
    const auto data = timeline->controller()->getCopyItemData();
    if (data.first < 0) return -1;
    m_scriptClipboard = data.second;
    return data.first;
}

int ScriptApi::scriptDuplicateClip(int clipId, int trackId, int position)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->isClip(clipId)) return -1;
    if (!scriptIsTrackId(timeline->model(), trackId)) return -1;
    auto model = timeline->model();
    QSet<int> before;
    for (const auto &it : model->m_allClips)
        before.insert(it.first);
    const QString copyString = TimelineFunctions::copyClips(model, {clipId}, clipId);
    if (!TimelineFunctions::pasteClips(model, copyString, trackId, position, i18n("Duplicate clip"), false)) return -1;
    for (const auto &it : model->m_allClips) {
        if (!before.contains(it.first)) {
            // The note lives on the playlist entry and is not part of the copy string
            const QString note = scriptGetClipNote(clipId);
            if (!note.isEmpty()) scriptSetClipNote(it.first, note);
            return it.first;
        }
    }
    return -1;
}

bool ScriptApi::scriptCutClips()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    const auto data = timeline->controller()->getCopyItemData();
    if (data.first < 0) return false;
    m_scriptClipboard = data.second;
    timeline->controller()->deleteSelectedClips();
    return true;
}

bool ScriptApi::scriptPasteClips(int position, int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    if (m_scriptClipboard.isEmpty() || trackId < 0 || position < 0) return false;
    return TimelineFunctions::pasteClips(timeline->model(), m_scriptClipboard, trackId, position);
}

QStringList ScriptApi::scriptGetAllClipIds()
{
    QStringList result;
    if (!pCore->currentDoc()) return result;

    auto model = pCore->projectItemModel();
    std::vector<QString> ids = model->getAllClipIds();
    for (const QString &id : ids) {
        result.append(id);
    }
    return result;
}

QStringList ScriptApi::scriptGetFolderClipIds(const QString &folderId)
{
    QStringList result;
    if (!pCore->currentDoc()) return result;

    auto model = pCore->projectItemModel();
    // Get folder and iterate its children
    auto folder = model->getFolderByBinId(folderId);
    if (!folder) return result;

    int count = folder->childCount();
    for (int i = 0; i < count; i++) {
        auto child = std::static_pointer_cast<AbstractProjectItem>(folder->child(i));
        if (child && child->itemType() == AbstractProjectItem::ClipItem) {
            result.append(child->clipId());
        }
    }
    return result;
}

QString ScriptApi::scriptGetProjectColorSpace()
{
    if (!pCore->currentDoc()) return QString();
    // Color space is stored as a project property
    return pCore->currentDoc()->getDocumentProperty(QStringLiteral("color_space"), QStringLiteral("709"));
}

bool ScriptApi::scriptSetProjectColorSpace(const QString &colorSpace)
{
    if (!pCore->currentDoc()) return false;
    pCore->currentDoc()->setDocumentProperty(QStringLiteral("color_space"), colorSpace);
    return true;
}

QVariantMap ScriptApi::scriptGetClipProperties(const QString &binId)
{
    QVariantMap props;
    if (!pCore->currentDoc()) return props;

    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return props;

    // Use cached AbstractProjectItem members instead of ClipController methods
    // that acquire m_producerLock. The producer lock can deadlock when called
    // from the main thread (D-Bus handler) while a background thread holds the
    // write lock and waits for the main event loop.
    props[QStringLiteral("name")] = clip->getData(AbstractProjectItem::DataName);
    props[QStringLiteral("type")] = clip->getData(AbstractProjectItem::ClipType);
    props[QStringLiteral("url")] = scriptClipUrl(clip);
    props[QStringLiteral("id")] = binId;

    // Duration: convert cached timecode string to frames.
    // Format is SMPTE: "HH:MM:SS:FF" or "HH:MM:SS;FF" (drop-frame).
    QString durationStr = clip->getData(AbstractProjectItem::DataDuration).toString();
    int fps = qRound(pCore->getCurrentFps());
    if (!durationStr.isEmpty() && fps > 0) {
        // Replace semicolons (drop-frame separator) with colons for uniform parsing
        QString normalized = durationStr.replace(QLatin1Char(';'), QLatin1Char(':'));
        QStringList parts = normalized.split(QLatin1Char(':'));
        if (parts.size() == 4) {
            props[QStringLiteral("duration")] = parts[0].toInt() * 3600 * fps + parts[1].toInt() * 60 * fps + parts[2].toInt() * fps + parts[3].toInt();
        } else {
            props[QStringLiteral("duration")] = 0;
        }
    } else {
        props[QStringLiteral("duration")] = 0;
    }

    return props;
}

bool ScriptApi::scriptDeleteBinClip(const QString &binId)
{
    if (!pCore->currentDoc()) return false;

    auto model = pCore->projectItemModel();
    auto clip = model->getClipByBinID(binId);
    if (!clip) return false;

    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    bool result = model->requestBinClipDeletion(clip, undo, redo);
    if (result) {
        pCore->pushUndo(undo, redo, i18n("Delete clip"));
    }
    return result;
}

bool ScriptApi::scriptRelinkBinClip(const QString &binId, const QString &newFilePath)
{
    if (!QFile::exists(newFilePath)) {
        qWarning() << "scriptRelinkBinClip: file does not exist:" << newFilePath;
        return false;
    }
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) {
        qWarning() << "scriptRelinkBinClip: clip not found:" << binId;
        return false;
    }
    // Same route as Bin::replaceSingleClip (one undoable EditClipCommand, full reload), without its modal dialogs:
    // a shorter replacement of a clip used in the timeline is refused instead of asking.
    if (clip->hasLimitedDuration() && clip->isIncludedInTimeline()) {
        Mlt::Producer replacement(pCore->getProjectProfile(), newFilePath.toUtf8().constData());
        if (!replacement.is_valid() || replacement.get_length() < int(clip->frameDuration())) {
            qWarning() << "scriptRelinkBinClip: replacement is invalid or shorter than the clip used in the timeline";
            return false;
        }
    }
    QMap<QString, QString> oldProps;
    QMap<QString, QString> newProps;
    oldProps.insert(QStringLiteral("resource"), clip->url());
    oldProps.insert(QStringLiteral("kdenlive:originalurl"), clip->url());
    oldProps.insert(QStringLiteral("kdenlive:clipname"), clip->clipName());
    oldProps.insert(QStringLiteral("kdenlive:proxy"), clip->getProducerProperty(QStringLiteral("kdenlive:proxy")));
    oldProps.insert(QStringLiteral("_fullreload"), QStringLiteral("1"));
    newProps.insert(QStringLiteral("resource"), newFilePath);
    newProps.insert(QStringLiteral("kdenlive:originalurl"), newFilePath);
    newProps.insert(QStringLiteral("kdenlive:clipname"), QFileInfo(newFilePath).fileName());
    newProps.insert(QStringLiteral("kdenlive:proxy"), QStringLiteral("-"));
    newProps.insert(QStringLiteral("_fullreload"), QStringLiteral("1"));
    pCore->bin()->slotEditClipCommand(clip->clipId(), oldProps, newProps);
    return true;
}

bool ScriptApi::scriptRenameBinClip(const QString &binId, const QString &newName)
{
    if (!pCore->currentDoc()) return false;
    if (newName.isEmpty()) return false;
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    return clip->rename(newName, 0);
}

bool ScriptApi::scriptMoveBinClip(const QString &binId, const QString &targetFolderId)
{
    if (!pCore->currentDoc()) return false;
    auto item = pCore->projectItemModel()->getItemByBinId(binId);
    if (!item) return false;
    auto currentParent = item->parent();
    if (!currentParent) return false;
    QString oldParentId = std::static_pointer_cast<AbstractProjectItem>(currentParent)->clipId();
    if (oldParentId == targetFolderId) return true; // already in target folder
    // Verify target folder exists
    auto targetFolder = pCore->projectItemModel()->getFolderByBinId(targetFolderId);
    if (!targetFolder) return false;
    QMap<QString, std::pair<QString, QString>> idsMap;
    idsMap.insert(binId, {targetFolderId, oldParentId});
    auto *moveCommand = new QUndoCommand();
    new MoveBinClipCommand(pCore->bin(), idsMap, moveCommand);
    pCore->currentDoc()->commandStack()->push(moveCommand);
    return true;
}

QVariantMap ScriptApi::scriptGetClipMetadata(const QString &binId)
{
    QVariantMap meta;
    if (!pCore->currentDoc()) return meta;

    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return meta;

    meta[QStringLiteral("id")] = binId;
    meta[QStringLiteral("name")] = clip->getData(AbstractProjectItem::DataName);
    meta[QStringLiteral("type")] = clip->getData(AbstractProjectItem::ClipType);
    meta[QStringLiteral("url")] = scriptClipUrl(clip);

    // File info
    QFileInfo fileInfo(clip->clipUrl());
    if (fileInfo.exists()) {
        meta[QStringLiteral("fileSize")] = fileInfo.size();
        meta[QStringLiteral("fileName")] = fileInfo.fileName();
    }

    // Try to get codec/resolution info from producer properties (safe, no lock)
    // TODO: verify getProducerProperty is safe in all contexts (reads from cached Mlt::Properties)
    meta[QStringLiteral("videoCodec")] = clip->getProducerProperty(QStringLiteral("meta.media.0.codec.name"));
    meta[QStringLiteral("audioCodec")] = clip->getProducerProperty(QStringLiteral("meta.media.1.codec.name"));
    meta[QStringLiteral("width")] = clip->getProducerProperty(QStringLiteral("meta.media.width"));
    meta[QStringLiteral("height")] = clip->getProducerProperty(QStringLiteral("meta.media.height"));
    meta[QStringLiteral("frameRate")] = clip->getProducerProperty(QStringLiteral("meta.media.frame_rate_num"));
    meta[QStringLiteral("sampleRate")] = clip->getProducerProperty(QStringLiteral("meta.media.1.codec.sample_rate"));
    meta[QStringLiteral("channels")] = clip->getProducerProperty(QStringLiteral("meta.media.1.codec.channels"));

    // Duration from cached data (safe approach from scriptGetClipProperties)
    QString durationStr = clip->getData(AbstractProjectItem::DataDuration).toString();
    int fps = qRound(pCore->getCurrentFps());
    if (!durationStr.isEmpty() && fps > 0) {
        QString normalized = durationStr.replace(QLatin1Char(';'), QLatin1Char(':'));
        QStringList parts = normalized.split(QLatin1Char(':'));
        if (parts.size() == 4) {
            meta[QStringLiteral("durationFrames")] = parts[0].toInt() * 3600 * fps + parts[1].toInt() * 60 * fps + parts[2].toInt() * fps + parts[3].toInt();
        }
    }
    meta[QStringLiteral("durationTimecode")] = durationStr;

    return meta;
}

int ScriptApi::scriptGetTrackCount(const QString &trackType)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return 0;

    QPair<int, int> counts = timeline->model()->getAVtracksCount();
    if (trackType == QStringLiteral("audio")) {
        return counts.second;
    }
    return counts.first; // video
}

QVariantMap ScriptApi::scriptGetTrackInfo(int trackIndex)
{
    QVariantMap info;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return info;

    auto model = timeline->model();
    QList<int> trackIds = model->getTracksIds(false); // video
    QList<int> audioIds = model->getTracksIds(true);  // audio
    QList<int> allIds;
    allIds.append(trackIds);
    allIds.append(audioIds);

    if (trackIndex < 0 || trackIndex >= allIds.size()) return info;

    int trackId = allIds.at(trackIndex);
    info[QStringLiteral("id")] = trackId;
    info[QStringLiteral("name")] = model->getTrackTagById(trackId);
    info[QStringLiteral("audio")] = model->isAudioTrack(trackId);
    info[QStringLiteral("position")] = model->getTrackPosition(trackId);
    return info;
}

QVariantList ScriptApi::scriptGetAllTracksInfo()
{
    QVariantList result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;

    auto model = timeline->model();
    QList<int> videoIds = model->getTracksIds(false);
    QList<int> audioIds = model->getTracksIds(true);

    for (int trackId : videoIds) {
        QVariantMap info;
        info[QStringLiteral("id")] = trackId;
        info[QStringLiteral("name")] = model->getTrackTagById(trackId);
        info[QStringLiteral("audio")] = false;
        info[QStringLiteral("position")] = model->getTrackPosition(trackId);
        int hide = model->getTrackProperty(trackId, QStringLiteral("hide")).toInt();
        info[QStringLiteral("mute")] = bool(hide & 2);
        info[QStringLiteral("hidden")] = bool(hide & 1);
        result.append(info);
    }
    for (int trackId : audioIds) {
        QVariantMap info;
        info[QStringLiteral("id")] = trackId;
        info[QStringLiteral("name")] = model->getTrackTagById(trackId);
        info[QStringLiteral("audio")] = true;
        info[QStringLiteral("position")] = model->getTrackPosition(trackId);
        int hide = model->getTrackProperty(trackId, QStringLiteral("hide")).toInt();
        info[QStringLiteral("mute")] = bool(hide & 2);
        info[QStringLiteral("hidden")] = bool(hide & 1);
        result.append(info);
    }
    return result;
}

int ScriptApi::scriptAddTrack(const QString &name, bool audioTrack)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;

    int newId = -1;
    int pos = timeline->model()->getTracksCount();
    bool success = timeline->model()->requestTrackInsertion(pos, newId, name, audioTrack);
    return success ? newId : -1;
}

bool ScriptApi::scriptDeleteTrack(int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    return timeline->model()->requestTrackDeletion(trackId);
}

bool ScriptApi::scriptInsertSpace(int trackId, int position, int duration, bool allTracks)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    if (duration <= 0) return false;

    int targetTrack = allTracks ? -1 : trackId;
    int cid = timeline->controller()->requestSpacerStartOperation(targetTrack, position);
    if (cid == -1) return false;

    int start = timeline->model()->getItemPosition(cid);
    return timeline->controller()->requestSpacerEndOperation(cid, start, start + duration, targetTrack, {}, -1);
}

bool ScriptApi::scriptRemoveSpace(int trackId, int position, bool allTracks)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    return TimelineFunctions::requestDeleteBlankAt(timeline->model(), trackId, position, allTracks);
}

int ScriptApi::scriptInsertClip(const QString &binClipId, int trackId, int position)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;
    if (!scriptIsTrackId(timeline->model(), trackId)) return -1;

    int newClipId = -1;
    bool success = timeline->model()->requestClipInsertion(binClipId, trackId, position, newClipId,
                                                           true, // logUndo
                                                           true, // refreshView
                                                           false // useTargets
    );
    return success ? newClipId : -1;
}

QVariantList ScriptApi::scriptInsertClipsSequentially(const QStringList &binClipIds, int trackId, int startPosition)
{
    QVariantList result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;
    if (!scriptIsTrackId(timeline->model(), trackId)) return result;

    int position = startPosition;
    for (const QString &binId : binClipIds) {
        int newClipId = -1;
        bool success = timeline->model()->requestClipInsertion(binId, trackId, position, newClipId, true, true, false);
        if (success && newClipId >= 0) {
            result.append(newClipId);
            // Advance position by the clip's duration
            int duration = timeline->model()->getClipPlaytime(newClipId);
            position += duration;
        } else {
            result.append(-1);
        }
    }
    return result;
}

bool ScriptApi::scriptMoveClip(int clipId, int trackId, int position)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsClipId(timeline->model(), clipId)) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;

    auto model = timeline->model();
    // Live finding (26.12 fork): a move on V1 resets the source in point of a slipped clip to 0 (on V2 it is kept).
    // Remember the in points of the clip and of its group and restore them inside the same undo step.
    std::unordered_set<int> affected{clipId};
    if (model->m_groups->isInGroup(clipId)) {
        affected = model->m_groups->getLeaves(model->m_groups->getRootId(clipId));
    }
    QMap<int, int> inBefore;
    for (int id : affected) {
        if (model->isClip(id)) inBefore.insert(id, model->getClipIn(id));
    }
    ScriptMacro macro(m_win, i18n("Move clip"));
    const bool moved = model->requestClipMove(clipId, trackId, position,
                                              true,  // moveMirrorTracks
                                              true,  // updateView
                                              true); // logUndo
    if (moved) {
        for (auto it = inBefore.constBegin(); it != inBefore.constEnd(); ++it) {
            const int now = model->getClipIn(it.key());
            if (now != it.value()) {
                model->requestClipSlip(it.key(), now - it.value(), true, true);
            }
        }
    }
    return moved;
}

int ScriptApi::scriptResizeClip(int clipId, int newDuration, bool fromRight)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;
    if (!scriptIsClipId(timeline->model(), clipId)) return -1;

    // The model takes a resize back when the clip's keyframes cannot follow (ClipModel::requestResize); an exception
    // that still reaches this slot must not end the program on a direct D-Bus call (only the batch catches)
    try {
        return timeline->model()->requestItemResize(clipId, newDuration, fromRight, true);
    } catch (const std::exception &e) {
        qWarning() << "scriptResizeClip" << clipId << newDuration << fromRight << "failed:" << e.what();
        return -1;
    }
}

bool ScriptApi::scriptDeleteTimelineClip(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsClipId(timeline->model(), clipId)) return false;

    return timeline->model()->requestItemDeletion(clipId, true);
}

QVariantList ScriptApi::scriptGetClipsOnTrack(int trackId)
{
    QVariantList result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;
    if (!scriptIsTrackId(timeline->model(), trackId)) return result;

    auto model = timeline->model();
    // Get all clips in range [0, max) on m_win track
    std::unordered_set<int> clipIds = model->getItemsInRange(trackId, 0, -1, false);
    for (int cid : clipIds) {
        if (!model->isClip(cid)) continue;
        QVariantMap info;
        info[QStringLiteral("id")] = cid;
        info[QStringLiteral("position")] = model->getClipPosition(cid);
        info[QStringLiteral("duration")] = model->getClipPlaytime(cid);
        info[QStringLiteral("trackId")] = model->getClipTrackId(cid);
        info[QStringLiteral("in")] = model->getClipIn(cid);
        QString binId = model->getClipBinId(cid);
        info[QStringLiteral("binId")] = binId;
        // Resolve human-readable name and source URL from bin
        if (!binId.isEmpty() && pCore->bin()) {
            info[QStringLiteral("name")] = pCore->bin()->getBinClipName(binId);
        }
        auto clip = pCore->projectItemModel()->getClipByBinID(binId);
        if (clip) {
            info[QStringLiteral("url")] = scriptClipUrl(clip);
        }
        result.append(info);
    }
    return result;
}

QVariantMap ScriptApi::scriptGetTimelineClipInfo(int clipId)
{
    QVariantMap info;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return info;

    auto model = timeline->model();
    if (!model->isClip(clipId)) return info;

    info[QStringLiteral("id")] = clipId;
    info[QStringLiteral("position")] = model->getClipPosition(clipId);
    info[QStringLiteral("duration")] = model->getClipPlaytime(clipId);
    info[QStringLiteral("trackId")] = model->getClipTrackId(clipId);
    auto inOut = model->getClipInOut(clipId);
    info[QStringLiteral("in")] = inOut.first;
    info[QStringLiteral("out")] = inOut.second;
    QString binId = model->getClipBinId(clipId);
    info[QStringLiteral("binId")] = binId;

    // Resolve bin clip name and source URL
    if (!binId.isEmpty() && pCore->bin()) {
        info[QStringLiteral("name")] = pCore->bin()->getBinClipName(binId);
    }
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (clip) {
        info[QStringLiteral("url")] = scriptClipUrl(clip);
        info[QStringLiteral("maxDuration")] = (int)clip->frameDuration();
    }
    return info;
}

bool ScriptApi::scriptSlipClip(int clipId, int offset)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    auto model = timeline->model();
    if (!scriptIsClipId(model, clipId)) return false;
    if (offset == 0) return true;
    // Direct model call (one undo step, a clip in a group slips with its group, like the slip tool). The old way
    // selected the clip through the controller and slipped the selection; the selection is not updated synchronously.
    // The model moves the in point BACKWARD for a positive offset (slip tool dragged to the right); the API promises
    // "positive = source window moves forward (later in the source)", so the sign is inverted here.
    return model->requestClipSlip(clipId, -offset, true, false) == -offset;
}

bool ScriptApi::scriptCutClip(int clipId, int position)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsClipId(timeline->model(), clipId)) return false;

    return TimelineFunctions::requestClipCut(timeline->model(), clipId, position);
}

bool ScriptApi::scriptRippleDelete(int clipId)
{
    // Delete clip and close the gap (ripple delete)
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    int position = timeline->model()->getClipPosition(clipId);
    int duration = timeline->model()->getClipPlaytime(clipId);

    // Delete the clip first
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    bool deleted = timeline->model()->requestItemDeletion(clipId, true);
    if (!deleted) return false;

    // Remove the gap left behind using removeSpace
    QPoint zone(position, position + duration);
    bool spaceRemoved = TimelineFunctions::removeSpace(timeline->model(), zone, undo, redo);
    if (spaceRemoved) {
        pCore->pushUndo(undo, redo, i18n("Ripple delete"));
    }
    return deleted;
}

bool ScriptApi::scriptRippleTrim(int clipId, int delta, bool fromRight)
{
    // Trim clip and shift all following clips by delta
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    int position = timeline->model()->getClipPosition(clipId);
    int duration = timeline->model()->getClipPlaytime(clipId);
    int newDuration = duration + delta;
    if (newDuration < 1) return false;

    Fun undo = []() { return true; };
    Fun redo = []() { return true; };

    // Resize the clip
    bool ok = timeline->model()->requestItemResize(clipId, newDuration, fromRight, true);
    if (!ok) return false;

    // Shift subsequent clips by delta to maintain ripple behavior
    if (delta < 0) {
        // Clip got shorter — remove the gap
        int gapStart = position + newDuration;
        if (!fromRight) {
            // Trimmed from left: gap is before clip at new position
            int newPosition = timeline->model()->getClipPosition(clipId);
            gapStart = newPosition + newDuration;
        }
        QPoint zone(gapStart, gapStart + (-delta));
        TimelineFunctions::removeSpace(timeline->model(), zone, undo, redo);
    } else if (delta > 0) {
        // Clip got longer — insert space to push subsequent clips
        int spaceStart = position + duration; // old end position
        if (!fromRight) {
            spaceStart = position;
        }
        QPoint zone(spaceStart, spaceStart + delta);
        TimelineFunctions::requestInsertSpace(timeline->model(), zone, undo, redo);
    }

    pCore->pushUndo(undo, redo, i18n("Ripple trim"));
    return true;
}

bool ScriptApi::scriptRollEdit(int clipId, int delta)
{
    // Move edit point between two adjacent clips (trim both)
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto model = timeline->model();
    int trackId = model->getClipTrackId(clipId);
    int position = model->getClipPosition(clipId);
    int duration = model->getClipPlaytime(clipId);
    int clipEnd = position + duration;

    // Find the adjacent clip to the right
    int nextClipId = model->getClipByPosition(trackId, clipEnd);
    if (nextClipId < 0 || !model->isClip(nextClipId)) return false;

    int nextDuration = model->getClipPlaytime(nextClipId);

    // Validate: new durations must be positive
    int newDuration = duration + delta;
    int newNextDuration = nextDuration - delta;
    if (newDuration < 1 || newNextDuration < 1) return false;

    // Resize current clip from right edge
    int result1 = model->requestItemResize(clipId, newDuration, true, false);
    if (result1 < 0) return false;

    // Resize next clip from left edge
    int result2 = model->requestItemResize(nextClipId, newNextDuration, false, true);
    if (result2 < 0) {
        // Revert first resize
        model->requestItemResize(clipId, duration, true, false);
        return false;
    }
    return true;
}

bool ScriptApi::scriptSlideEdit(int clipId, int delta)
{
    // Move clip without changing its duration (adjust neighbor trim points)
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    auto model = timeline->model();
    int trackId = model->getClipTrackId(clipId);
    int position = model->getClipPosition(clipId);
    int duration = model->getClipPlaytime(clipId);

    // Find adjacent clips
    int prevClipId = (position > 0) ? model->getClipByPosition(trackId, position - 1) : -1;
    int nextClipId = model->getClipByPosition(trackId, position + duration);

    // Validate we have at least one neighbor to adjust
    if (prevClipId < 0 && nextClipId < 0) return false;

    // Check that neighbors can absorb the delta
    if (prevClipId >= 0 && model->isClip(prevClipId)) {
        int prevDur = model->getClipPlaytime(prevClipId);
        if (prevDur + delta < 1) return false;
    }
    if (nextClipId >= 0 && model->isClip(nextClipId)) {
        int nextDur = model->getClipPlaytime(nextClipId);
        if (nextDur - delta < 1) return false;
    }

    // Adjust previous clip (extend/shrink right edge)
    if (prevClipId >= 0 && model->isClip(prevClipId)) {
        int prevDur = model->getClipPlaytime(prevClipId);
        model->requestItemResize(prevClipId, prevDur + delta, true, false);
    }

    // Move the clip itself
    model->requestClipMove(clipId, trackId, position + delta, true, true, false);

    // Adjust next clip (shrink/extend left edge)
    if (nextClipId >= 0 && model->isClip(nextClipId)) {
        int nextDur = model->getClipPlaytime(nextClipId);
        model->requestItemResize(nextClipId, nextDur - delta, false, true);
    }

    return true;
}

bool ScriptApi::scriptSplitAudio(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    QList<int> audioTracks = timeline->model()->getActiveAudioTrackIndexes();
    if (audioTracks.isEmpty()) return false;

    return TimelineFunctions::requestSplitAudio(timeline->model(), clipId, audioTracks);
}

bool ScriptApi::scriptSetTrackMute(int trackId, bool mute)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;

    auto model = timeline->model();
    int currentHide = model->getTrackProperty(trackId, QStringLiteral("hide")).toInt();
    int newHide;
    if (mute) {
        newHide = currentHide | 2; // set audio-mute bit
    } else {
        newHide = currentHide & ~2; // clear audio-mute bit
    }
    model->setTrackProperty(trackId, QStringLiteral("hide"), QString::number(newHide));
    return true;
}

bool ScriptApi::scriptGetTrackMute(int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    return timeline->model()->getTrackProperty(trackId, QStringLiteral("hide")).toInt() & 2;
}

bool ScriptApi::scriptSetTrackLocked(int trackId, bool locked)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    timeline->model()->setTrackLockedState(trackId, locked);
    return true;
}

bool ScriptApi::scriptGetTrackLocked(int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    return timeline->model()->trackIsLocked(trackId);
}

bool ScriptApi::scriptSetTrackHidden(int trackId, bool hidden)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;

    auto model = timeline->model();
    int currentHide = model->getTrackProperty(trackId, QStringLiteral("hide")).toInt();
    int newHide;
    if (hidden) {
        newHide = currentHide | 1; // set video-hide bit
    } else {
        newHide = currentHide & ~1; // clear video-hide bit
    }
    model->setTrackProperty(trackId, QStringLiteral("hide"), QString::number(newHide));
    return true;
}

bool ScriptApi::scriptGetTrackHidden(int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    return timeline->model()->getTrackProperty(trackId, QStringLiteral("hide")).toInt() & 1;
}

QString ScriptApi::scriptGetTrackName(int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return QString();
    if (!scriptIsTrackId(timeline->model(), trackId)) return QString();
    return timeline->model()->getTrackProperty(trackId, QStringLiteral("kdenlive:track_name")).toString();
}

bool ScriptApi::scriptSetTrackName(int trackId, const QString &name)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    timeline->model()->setTrackProperty(trackId, QStringLiteral("kdenlive:track_name"), name);
    return true;
}

int ScriptApi::scriptGetTrackColor(int trackId)
{
    // Kdenlive does not store per-track colors as properties.
    // Track colors are computed from the Qt palette in QML (Timeline.qml getTrackColor()).
    // There is no kdenlive:track_color or similar MLT property to read.
    Q_UNUSED(trackId);
    return -1;
}

bool ScriptApi::scriptSetTrackColor(int trackId, int color)
{
    // Kdenlive does not support per-track custom colors.
    // Track colors are theme-derived (palette-based) in QML, not stored as properties.
    Q_UNUSED(trackId);
    Q_UNUSED(color);
    return false;
}

bool ScriptApi::scriptGetTrackSolo(int trackId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    // Solo = all other audio tracks muted, m_win one not
    // Check via track property
    return timeline->model()->getTrackProperty(trackId, QStringLiteral("kdenlive:solo")).toInt() != 0;
}

bool ScriptApi::scriptSetTrackSolo(int trackId, bool solo)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsTrackId(timeline->model(), trackId)) return false;
    // TODO: Verify kdenlive:solo property exists in TimelineModel
    timeline->model()->setTrackProperty(trackId, QStringLiteral("kdenlive:solo"), solo ? QStringLiteral("1") : QStringLiteral("0"));
    return true;
}

QVariantList ScriptApi::scriptGetAudioLevels(const QString &binId, int stream, int downsample, int mode)
{
    QVariantList result;
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return result;

    QVector<int16_t> levels = clip->audioFrameCache(stream);
    if (levels.isEmpty()) return result;

    int16_t maxVal = clip->getAudioMax(stream);
    if (maxVal <= 0) maxVal = 1;

    int step = qMax(1, downsample);
    double normMax = double(maxVal);

    for (int i = 0; i < levels.size(); i += step) {
        int end = qMin(i + step, levels.size());
        if (mode == 1) {
            // RMS mode
            double sumSq = 0.0;
            int count = 0;
            for (int j = i; j < end; ++j) {
                double v = double(levels[j]) / normMax;
                sumSq += v * v;
                ++count;
            }
            result.append(count > 0 ? std::sqrt(sumSq / count) : 0.0);
        } else {
            // Peak mode (default)
            int16_t peak = 0;
            for (int j = i; j < end; ++j) {
                peak = qMax(peak, qAbs(levels[j]));
            }
            result.append(double(peak) / normMax);
        }
    }
    return result;
}

bool ScriptApi::scriptAddGuide(int frame, const QString &comment, int category)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;

    auto guideModel = timeline->model()->getGuideModel();
    if (!guideModel) return false;

    double fps = pCore->getCurrentFps();
    GenTime pos(frame, fps);
    return guideModel->addMarker(pos, comment, category);
}

QVariantList ScriptApi::scriptGetGuides()
{
    QVariantList result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;

    auto guideModel = timeline->model()->getGuideModel();
    if (!guideModel) return result;

    double fps = pCore->getCurrentFps();
    // MarkerListModel stores markers sorted by GenTime
    QList<CommentedTime> markers = guideModel->getAllMarkers();
    for (const CommentedTime &marker : markers) {
        QVariantMap m;
        m[QStringLiteral("frame")] = marker.time().frames(fps);
        m[QStringLiteral("comment")] = marker.comment();
        m[QStringLiteral("category")] = marker.markerType();
        result.append(m);
    }
    return result;
}

bool ScriptApi::scriptDeleteGuide(int frame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;

    auto guideModel = timeline->model()->getGuideModel();
    if (!guideModel) return false;

    double fps = pCore->getCurrentFps();
    GenTime pos(frame, fps);
    return guideModel->removeMarker(pos);
}

bool ScriptApi::scriptDeleteGuidesByCategory(int category)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;

    auto guideModel = timeline->model()->getGuideModel();
    if (!guideModel) return false;

    double fps = pCore->getCurrentFps();
    QList<CommentedTime> markers = guideModel->getAllMarkers();
    bool anyDeleted = false;
    for (const CommentedTime &marker : markers) {
        if (marker.markerType() == category) {
            if (guideModel->removeMarker(marker.time())) {
                anyDeleted = true;
            }
        }
    }
    return anyDeleted;
}

bool ScriptApi::scriptAddClipMarker(const QString &binId, int frame, const QString &comment, int category)
{
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    auto markerModel = clip->getMarkerModel();
    if (!markerModel) return false;
    double fps = pCore->getCurrentFps();
    GenTime pos(frame, fps);
    return markerModel->addMarker(pos, comment, category);
}

QVariantList ScriptApi::scriptGetClipMarkers(const QString &binId)
{
    QVariantList result;
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return result;
    auto markerModel = clip->getMarkerModel();
    if (!markerModel) return result;
    double fps = pCore->getCurrentFps();
    QList<CommentedTime> markers = markerModel->getAllMarkers();
    for (const CommentedTime &marker : markers) {
        QVariantMap m;
        m[QStringLiteral("frame")] = marker.time().frames(fps);
        m[QStringLiteral("comment")] = marker.comment();
        m[QStringLiteral("category")] = marker.markerType();
        result.append(m);
    }
    return result;
}

bool ScriptApi::scriptDeleteClipMarker(const QString &binId, int frame)
{
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    auto markerModel = clip->getMarkerModel();
    if (!markerModel) return false;
    double fps = pCore->getCurrentFps();
    GenTime pos(frame, fps);
    return markerModel->removeMarker(pos);
}

bool ScriptApi::scriptDeleteClipMarkersByCategory(const QString &binId, int category)
{
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;
    auto markerModel = clip->getMarkerModel();
    if (!markerModel) return false;
    QList<CommentedTime> markers = markerModel->getAllMarkers();
    bool anyDeleted = false;
    for (const CommentedTime &marker : markers) {
        if (marker.markerType() == category) {
            if (markerModel->removeMarker(marker.time())) {
                anyDeleted = true;
            }
        }
    }
    return anyDeleted;
}

// TODO: Verify getAllMarkers() returns sorted CommentedTime list — confirm during compilation
int ScriptApi::scriptGoToNextMarker()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return -1;

    auto model = timeline->model()->getGuideModel();
    if (!model) return -1;

    int currentPos = pCore->getMonitorPosition();
    // Get all guides sorted by frame
    auto guides = model->getAllMarkers();
    for (const auto &marker : guides) {
        int frame = marker.time().frames(pCore->getCurrentFps());
        if (frame > currentPos) {
            pCore->seekMonitor(Kdenlive::ProjectMonitor, frame);
            return frame;
        }
    }
    return -1; // No next marker
}

int ScriptApi::scriptGoToPreviousMarker()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return -1;

    auto model = timeline->model()->getGuideModel();
    if (!model) return -1;

    int currentPos = pCore->getMonitorPosition();
    auto guides = model->getAllMarkers();
    int prevFrame = -1;
    for (const auto &marker : guides) {
        int frame = marker.time().frames(pCore->getCurrentFps());
        if (frame < currentPos) {
            prevFrame = frame;
        } else {
            break;
        }
    }
    if (prevFrame >= 0) {
        pCore->seekMonitor(Kdenlive::ProjectMonitor, prevFrame);
    }
    return prevFrame;
}

int ScriptApi::scriptGroupClips(const QList<int> &itemIds)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;

    std::unordered_set<int> ids(itemIds.begin(), itemIds.end());
    if (static_cast<int>(ids.size()) < 2) return -1;

    return timeline->model()->requestClipsGroup(ids, true, GroupType::Normal);
}

bool ScriptApi::scriptUngroupClips(int itemId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsItemId(timeline->model(), itemId)) return false;
    if (!timeline->model()->isInGroup(itemId)) return false;

    return timeline->model()->requestClipUngroup(itemId, true);
}

QVariantMap ScriptApi::scriptGetGroupInfo(int itemId)
{
    QVariantMap result;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return result;
    if (!scriptIsItemId(timeline->model(), itemId)) return result;

    auto model = timeline->model();

    bool inGroup = model->isInGroup(itemId);
    result[QStringLiteral("isInGroup")] = inGroup;
    result[QStringLiteral("isGroup")] = model->isGroup(itemId);

    if (!inGroup) {
        // Item is not grouped — return minimal info, avoid calling getType on a leaf
        result[QStringLiteral("rootId")] = itemId;
        result[QStringLiteral("groupType")] = QStringLiteral("Leaf");
        result[QStringLiteral("members")] = QVariantList();
        return result;
    }

    int rootId = model->getGroupRootId(itemId);
    result[QStringLiteral("rootId")] = rootId;
    result[QStringLiteral("groupType")] = groupTypeToStr(model->getGroupType(rootId));

    // Collect leaf members (clips/compositions) of the root group
    std::unordered_set<int> leaves = model->getGroupElements(itemId);
    QVariantList memberList;
    memberList.reserve(int(leaves.size()));
    for (int leaf : leaves) {
        QVariantMap member;
        member[QStringLiteral("id")] = leaf;
        if (model->isClip(leaf)) {
            member[QStringLiteral("type")] = QStringLiteral("clip");
            member[QStringLiteral("trackId")] = model->getClipTrackId(leaf);
            member[QStringLiteral("position")] = model->getClipPosition(leaf);
        } else if (model->isComposition(leaf)) {
            member[QStringLiteral("type")] = QStringLiteral("composition");
            member[QStringLiteral("trackId")] = model->getCompositionTrackId(leaf);
            member[QStringLiteral("position")] = model->getCompositionPosition(leaf);
        }
        memberList.append(member);
    }
    result[QStringLiteral("members")] = memberList;

    return result;
}

bool ScriptApi::scriptRemoveFromGroup(int itemId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!scriptIsItemId(timeline->model(), itemId)) return false;
    if (!timeline->model()->isInGroup(itemId)) return false;

    return timeline->model()->requestRemoveFromGroup(itemId, true);
}

QVariantList ScriptApi::scriptGetSelection()
{
    QVariantList result;
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return result;
    const QList<int> sel = m_win->getCurrentTimeline()->controller()->selection();
    for (int id : sel) {
        result.append(id);
    }
    return result;
}

bool ScriptApi::scriptSetSelection(const QList<int> &ids)
{
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return false;
    m_win->getCurrentTimeline()->controller()->selectItems(ids);
    return true;
}

bool ScriptApi::scriptAddToSelection(int itemId, bool clear)
{
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return false;
    auto model = m_win->getCurrentTimeline()->controller()->getModel();
    if (!model) return false;
    model->requestAddToSelection(itemId, clear);
    return true;
}

bool ScriptApi::scriptClearSelection()
{
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return false;
    auto model = m_win->getCurrentTimeline()->controller()->getModel();
    if (!model) return false;
    return model->requestClearSelection();
}

bool ScriptApi::scriptSelectAll()
{
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return false;
    m_win->getCurrentTimeline()->controller()->selectAll();
    return true;
}

bool ScriptApi::scriptSelectCurrentTrack()
{
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return false;
    m_win->getCurrentTimeline()->controller()->selectCurrentTrack();
    return true;
}

bool ScriptApi::scriptSelectItems(const QList<int> &trackIds, int startFrame, int endFrame)
{
    if (!m_win->getCurrentTimeline() || !m_win->getCurrentTimeline()->controller()) return false;
    QVariantList tracks;
    for (int tid : trackIds) {
        tracks.append(tid);
    }
    // addToSelect=false, selectBottomCompositions=true, selectSubTitles=true
    m_win->getCurrentTimeline()->controller()->selectItems(tracks, startFrame, endFrame, false, true, true);
    return true;
}
