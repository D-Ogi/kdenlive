// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifndef NODBUS
#include <QtDBus/qtdbusglobal.h>
#else
#define Q_NOREPLY
#endif
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class MainWindow;

/** @brief D-Bus scripting API (interface org.kde.kdenlive.scripting, object /MainWindow).
 *  Kept out of MainWindow so that upstream rebases do not touch it. Implementation is split by topic in scriptapi_*.cpp. */
class ScriptApi : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kdenlive.scripting")

public:
    explicit ScriptApi(MainWindow *win);
    /** @brief Register this object on the session bus at /MainWindow. Returns false on failure. */
    bool registerOnBus();

public Q_SLOTS:
    Q_SCRIPTABLE QString scriptNewProject(const QString &name);
    Q_SCRIPTABLE bool scriptOpenProject(const QString &filePath);
    /** @brief New project without any window. With unsaved changes: refused ("refused: unsaved changes") unless
     *  discard, which drops the changes without asking. Returns {ok, error, name}. */
    Q_SCRIPTABLE QVariantMap scriptNewProjectEx(bool discard);
    /** @brief Open a .kdenlive file without the save question: as scriptNewProjectEx for unsaved changes; a missing
     *  file or an archive is an error, not a window. Returns {ok, error, path}. */
    Q_SCRIPTABLE QVariantMap scriptOpenProjectEx(const QString &filePath, bool discard);
    Q_SCRIPTABLE bool scriptSaveProject();
    Q_SCRIPTABLE bool scriptSaveProjectAs(const QString &filePath);
    Q_SCRIPTABLE QString scriptGetProjectName();
    Q_SCRIPTABLE QString scriptGetProjectPath();
    Q_SCRIPTABLE double scriptGetProjectFps();
    Q_SCRIPTABLE int scriptGetProjectResolutionWidth();
    Q_SCRIPTABLE int scriptGetProjectResolutionHeight();
    Q_SCRIPTABLE QString scriptGetProjectProperty(const QString &key);
    Q_SCRIPTABLE bool scriptSetProjectProperty(const QString &key, const QString &value);
    Q_SCRIPTABLE int scriptGetProjectDuration();
    Q_SCRIPTABLE QString scriptGetProjectColorSpace();
    Q_SCRIPTABLE bool scriptSetProjectColorSpace(const QString &colorSpace);
    Q_SCRIPTABLE int scriptGetProjectAudioSampleRate();
    Q_SCRIPTABLE QStringList scriptImportMedia(const QStringList &filePaths, const QString &folderId = QStringLiteral("-1"));
    Q_SCRIPTABLE QString scriptCreateFolder(const QString &name, const QString &parentId = QStringLiteral("-1"));
    Q_SCRIPTABLE QStringList scriptGetAllClipIds();
    Q_SCRIPTABLE QStringList scriptGetFolderClipIds(const QString &folderId);
    Q_SCRIPTABLE QVariantMap scriptGetClipProperties(const QString &binId);
    Q_SCRIPTABLE bool scriptDeleteBinClip(const QString &binId);
    Q_SCRIPTABLE QString scriptCreateTitleClip(const QString &titleXml, int durationFrames, const QString &clipName = QStringLiteral("Title clip"),
                                               const QString &parentFolderId = QStringLiteral("-1"));
    Q_SCRIPTABLE QString scriptGetTitleXml(const QString &binId);
    Q_SCRIPTABLE bool scriptSetTitleXml(const QString &binId, const QString &newXml);
    Q_SCRIPTABLE bool scriptRenameBinClip(const QString &binId, const QString &newName);
    Q_SCRIPTABLE bool scriptMoveBinClip(const QString &binId, const QString &targetFolderId);
    Q_SCRIPTABLE QVariantMap scriptGetClipMetadata(const QString &binId);
    Q_SCRIPTABLE int scriptGetTrackCount(const QString &trackType);
    Q_SCRIPTABLE QVariantMap scriptGetTrackInfo(int trackIndex);
    Q_SCRIPTABLE QVariantList scriptGetAllTracksInfo();
    Q_SCRIPTABLE int scriptAddTrack(const QString &name, bool audioTrack);
    Q_SCRIPTABLE bool scriptDeleteTrack(int trackId);
    Q_SCRIPTABLE bool scriptInsertSpace(int trackId, int position, int duration, bool allTracks);
    Q_SCRIPTABLE bool scriptRemoveSpace(int trackId, int position, bool allTracks);
    Q_SCRIPTABLE int scriptInsertClip(const QString &binClipId, int trackId, int position);
    Q_SCRIPTABLE QVariantList scriptInsertClipsSequentially(const QStringList &binClipIds, int trackId, int startPosition);
    Q_SCRIPTABLE bool scriptMoveClip(int clipId, int trackId, int position);
    Q_SCRIPTABLE int scriptResizeClip(int clipId, int newDuration, bool fromRight);
    Q_SCRIPTABLE bool scriptDeleteTimelineClip(int clipId);
    Q_SCRIPTABLE QVariantList scriptGetClipsOnTrack(int trackId);
    Q_SCRIPTABLE QVariantMap scriptGetTimelineClipInfo(int clipId);
    Q_SCRIPTABLE bool scriptSlipClip(int clipId, int offset);
    Q_SCRIPTABLE bool scriptCutClip(int clipId, int position);
    Q_SCRIPTABLE bool scriptRippleDelete(int clipId);
    Q_SCRIPTABLE bool scriptRippleTrim(int clipId, int delta, bool fromRight);
    Q_SCRIPTABLE bool scriptRollEdit(int clipId, int delta);
    Q_SCRIPTABLE bool scriptSlideEdit(int clipId, int delta);
    Q_SCRIPTABLE bool scriptAddMix(int clipIdA, int clipIdB, int durationFrames);
    /** Mix of a given type (transition id from scriptGetAvailableTransitions, e.g. luma, mix, wipe). */
    Q_SCRIPTABLE bool scriptAddMixOfType(int clipIdA, int clipIdB, int durationFrames, const QString &transitionId);
    /** Parameter of the mix that ends at clipId (second clip of the mix), same path as the mix panel. */
    Q_SCRIPTABLE bool scriptSetMixParam(int clipId, const QString &paramName, const QString &value);
    Q_SCRIPTABLE int scriptAddComposition(const QString &transitionId, int trackId, int position, int duration);
    Q_SCRIPTABLE bool scriptRemoveMix(int clipId);
    Q_SCRIPTABLE QVariantList scriptGetAvailableTransitions();
    Q_SCRIPTABLE QVariantMap scriptGetMixParams(int clipId);
    Q_SCRIPTABLE bool scriptSetMixDuration(int clipId, int newDuration);
    Q_SCRIPTABLE QVariantList scriptGetCompositions();
    Q_SCRIPTABLE QVariantMap scriptGetCompositionInfo(int compoId);
    Q_SCRIPTABLE bool scriptMoveComposition(int compoId, int trackId, int position);
    Q_SCRIPTABLE int scriptResizeComposition(int compoId, int newDuration, bool fromRight);
    Q_SCRIPTABLE bool scriptDeleteComposition(int compoId);
    Q_SCRIPTABLE QVariantList scriptGetCompositionTypes();
    Q_SCRIPTABLE bool scriptSetCompositionParam(int compoId, const QString &paramName, const QString &paramValue);
    Q_SCRIPTABLE QString scriptGetCompositionParam(int compoId, const QString &paramName);
    Q_SCRIPTABLE Q_NOREPLY void exitApp();
    Q_SCRIPTABLE QVariantList scriptGetAvailableEffects();
    Q_SCRIPTABLE bool scriptAddClipEffect(int clipId, const QString &effectId, const QStringList &paramKeys, const QStringList &paramValues);
    Q_SCRIPTABLE bool scriptRemoveClipEffect(int clipId, const QString &effectId);
    Q_SCRIPTABLE QString scriptGetClipEffects(int clipId);
    /** @brief Asset ids of the effects on a timeline clip (e.g. "qtblend", "ae.fill"), in stack order. Names from scriptGetClipEffects are translated. */
    Q_SCRIPTABLE QStringList scriptGetClipEffectIds(int clipId);
    /** @brief Free text note stored on a timeline clip (producer property kdenlive:agent_note, saved with the project). Empty when none. */
    Q_SCRIPTABLE QString scriptGetClipNote(int clipId);
    Q_SCRIPTABLE bool scriptSetClipNote(int clipId, const QString &text);
    /** @brief Open an undo group: every undoable change until scriptEndUndoGroup becomes one undo step named label. Groups nest. */
    Q_SCRIPTABLE bool scriptBeginUndoGroup(const QString &label);
    /** @brief Many scripting calls in one D-Bus call. request: JSON {"calls": [{"method", "args"}], "label", "stop_on_error"}
     *  or "@<path>" of a UTF-8 file holding it. Returns one line of ASCII JSON with the result or error of each call. */
    Q_SCRIPTABLE QString scriptBatch(const QString &request);
    /** @brief Create a color clip in the bin, undoable. color: #RRGGBB, #RRGGBBAA, 0xRRGGBBAA or a color name;
     *  folderId "-1" = root folder. Returns the bin id, or "-1" on error. */
    Q_SCRIPTABLE QString scriptCreateColorClip(const QString &name, const QString &color, int durationFrames, const QString &folderId = QStringLiteral("-1"));
    /** @brief Versions: kdenlive, mlt, qt, scripting (this API's revision, raised when methods change). */
    Q_SCRIPTABLE QVariantMap scriptGetVersion();
    /** @brief Close the innermost undo group. False when no group is open. */
    Q_SCRIPTABLE bool scriptEndUndoGroup();
    Q_SCRIPTABLE bool scriptSetEffectParam(int clipId, const QString &effectId, const QString &paramName, const QString &paramValue);
    Q_SCRIPTABLE QString scriptGetEffectParam(int clipId, const QString &effectId, const QString &paramName);
    Q_SCRIPTABLE bool scriptSetEffectExpression(int clipId, const QString &effectId, const QString &paramName, const QString &expression, double baseValue);
    Q_SCRIPTABLE bool scriptClearEffectExpression(int clipId, const QString &effectId, const QString &paramName);
    Q_SCRIPTABLE QString scriptCopyClipEffects(int clipId);
    Q_SCRIPTABLE bool scriptPasteClipEffects(int targetClipId, const QString &effectsXml);
    Q_SCRIPTABLE bool scriptSetClipSpeed(int clipId, double speed, bool pitchCompensate);
    Q_SCRIPTABLE QVariantList scriptGetEffectKeyframes(int clipId, int effectIndex);
    Q_SCRIPTABLE bool scriptAddEffectKeyframe(int clipId, int effectIndex, int frame, double normalizedValue, int keyframeType);
    Q_SCRIPTABLE bool scriptRemoveEffectKeyframe(int clipId, int effectIndex, int frame);
    Q_SCRIPTABLE bool scriptUpdateEffectKeyframe(int clipId, int effectIndex, int oldFrame, int newFrame, double normalizedValue);
    Q_SCRIPTABLE QVariantList scriptGetEffectKeyframesByParam(int clipId, const QString &effectId, const QString &paramName);
    Q_SCRIPTABLE bool scriptAddEffectKeyframeByParam(int clipId, const QString &effectId, const QString &paramName, int frame, const QString &value,
                                                     int keyframeType);
    Q_SCRIPTABLE bool scriptRemoveEffectKeyframeByParam(int clipId, const QString &effectId, const QString &paramName, int frame);
    Q_SCRIPTABLE bool scriptEnableTimeRemap(int clipId, bool enable);
    Q_SCRIPTABLE QVariantMap scriptGetTimeRemap(int clipId);
    Q_SCRIPTABLE bool scriptSetTimeRemap(int clipId, const QString &timeMap, int pitch, const QString &imageMode);
    Q_SCRIPTABLE QVariantList scriptGetClipTransformKeyframes(int clipId);
    Q_SCRIPTABLE bool scriptSetClipTransform(int clipId, int frame, int x, int y, int width, int height, double opacity);
    Q_SCRIPTABLE bool scriptRemoveClipTransformKeyframe(int clipId, int frame);
    Q_SCRIPTABLE double scriptGetClipOpacity(int clipId);
    Q_SCRIPTABLE bool scriptSetClipOpacity(int clipId, double opacity);
    Q_SCRIPTABLE bool scriptIsClipEnabled(int clipId);
    Q_SCRIPTABLE bool scriptSetClipEnabled(int clipId, bool enabled);
    Q_SCRIPTABLE QString scriptGetClipColor(int clipId);
    Q_SCRIPTABLE bool scriptSetClipColor(int clipId, const QString &colorTag);
    Q_SCRIPTABLE QString scriptGetTrackName(int trackId);
    Q_SCRIPTABLE bool scriptSetTrackName(int trackId, const QString &name);
    Q_SCRIPTABLE int scriptGetTrackColor(int trackId);
    Q_SCRIPTABLE bool scriptSetTrackColor(int trackId, int color);
    Q_SCRIPTABLE bool scriptGetTrackSolo(int trackId);
    Q_SCRIPTABLE bool scriptSetTrackSolo(int trackId, bool solo);
    Q_SCRIPTABLE bool scriptSplitAudio(int clipId);
    Q_SCRIPTABLE bool scriptSetClipVolume(int clipId, double dB);
    Q_SCRIPTABLE double scriptGetClipVolume(int clipId);
    Q_SCRIPTABLE bool scriptSetAudioFade(int clipId, int fadeInFrames, int fadeOutFrames);
    Q_SCRIPTABLE bool scriptSetClipPan(int clipId, double pan);
    Q_SCRIPTABLE double scriptGetClipPan(int clipId);
    Q_SCRIPTABLE bool scriptSetTrackMute(int trackId, bool mute);
    Q_SCRIPTABLE bool scriptGetTrackMute(int trackId);
    Q_SCRIPTABLE bool scriptSetTrackLocked(int trackId, bool locked);
    Q_SCRIPTABLE bool scriptGetTrackLocked(int trackId);
    Q_SCRIPTABLE bool scriptSetTrackHidden(int trackId, bool hidden);
    Q_SCRIPTABLE bool scriptGetTrackHidden(int trackId);
    Q_SCRIPTABLE QVariantList scriptGetAudioLevels(const QString &binId, int stream, int downsample, int mode = 0);
    Q_SCRIPTABLE bool scriptAddGuide(int frame, const QString &comment, int category);
    Q_SCRIPTABLE QVariantList scriptGetGuides();
    Q_SCRIPTABLE bool scriptDeleteGuide(int frame);
    Q_SCRIPTABLE bool scriptDeleteGuidesByCategory(int category);
    Q_SCRIPTABLE bool scriptAddClipMarker(const QString &binId, int frame, const QString &comment, int category);
    Q_SCRIPTABLE QVariantList scriptGetClipMarkers(const QString &binId);
    Q_SCRIPTABLE bool scriptDeleteClipMarker(const QString &binId, int frame);
    Q_SCRIPTABLE bool scriptDeleteClipMarkersByCategory(const QString &binId, int category);
    Q_SCRIPTABLE bool scriptRenderWithParams(const QString &outputFile, const QString &presetName, int inFrame, int outFrame, const QStringList &paramKeys,
                                             const QStringList &paramValues);
    /** @brief Render presets: [{name, group, extension, editable, error}] */
    Q_SCRIPTABLE QVariantList scriptGetRenderPresets();
    /** @brief Put a render in Kdenlive's own job queue (Render dialog, jobs tab), without any window.
     *  in / out: first frame and first frame NOT rendered, -1 = project start / end. An existing output file is refused
     *  unless overwrite. Returns {ok, error, output, warning}. No undo step, the project stays unmodified. */
    Q_SCRIPTABLE QVariantMap scriptStartRender(const QString &presetName, const QString &outputFile, int inFrame, int outFrame, bool overwrite,
                                               const QStringList &paramKeys, const QStringList &paramValues);
    /** @brief Jobs of the render queue: [{path, state, progress, error, message, started, finished, seconds}] */
    Q_SCRIPTABLE QVariantList scriptGetRenderJobs();
    /** @brief Abort a running job or remove a waiting one, no confirmation window: {ok, error} */
    Q_SCRIPTABLE QVariantMap scriptAbortRenderJob(const QString &outputPath);
    Q_SCRIPTABLE bool scriptSetProjectProfile(int width, int height, int fpsNum, int fpsDen);
    Q_SCRIPTABLE int scriptCopyClips();
    Q_SCRIPTABLE bool scriptCutClips();
    Q_SCRIPTABLE bool scriptPasteClips(int position, int trackId);
    /** Copy of a clip (same producer, effects, note) at a position on a track, without selection or clipboard. Returns the new clip id or -1. */
    Q_SCRIPTABLE int scriptDuplicateClip(int clipId, int trackId, int position);
    Q_SCRIPTABLE void scriptSeek(int frame);
    Q_SCRIPTABLE int scriptGetPosition();
    Q_SCRIPTABLE void scriptPlay();
    Q_SCRIPTABLE void scriptPause();
    Q_SCRIPTABLE bool scriptSetPlaybackSpeed(double speed);
    Q_SCRIPTABLE double scriptGetPlaybackSpeed();
    Q_SCRIPTABLE int scriptGoToNextMarker();
    Q_SCRIPTABLE int scriptGoToPreviousMarker();
    Q_SCRIPTABLE int scriptGoToNextEdit();
    Q_SCRIPTABLE int scriptGoToPreviousEdit();
    Q_SCRIPTABLE QVariantList scriptDetectScenes(const QString &binClipId, double threshold = 0.4, int minDuration = 0);
    Q_SCRIPTABLE QString scriptCreateSequence(const QString &name, int audioTracks, int videoTracks, const QString &parentFolder = QStringLiteral("-1"));
    Q_SCRIPTABLE QVariantList scriptGetSequences();
    Q_SCRIPTABLE QVariantMap scriptGetActiveSequence();
    Q_SCRIPTABLE bool scriptSetActiveSequence(const QString &uuid);
    Q_SCRIPTABLE QVariantMap scriptGetZone();
    Q_SCRIPTABLE bool scriptSetZone(int inFrame, int outFrame);
    Q_SCRIPTABLE bool scriptSetZoneIn(int inFrame);
    Q_SCRIPTABLE bool scriptSetZoneOut(int outFrame);
    Q_SCRIPTABLE bool scriptExtractZone(int inFrame, int outFrame, bool liftOnly);
    Q_SCRIPTABLE bool scriptFillFrame(int clipId);
    Q_SCRIPTABLE QString scriptRenderBinFrame(const QString &binId, int frame, int width, int height, const QString &outputPath);
    Q_SCRIPTABLE QString scriptRenderTimelineFrame(int frame, int width, int height, const QString &outputPath);
    Q_SCRIPTABLE QString scriptCaptureWindow(int maxSize, const QString &outputPath);
    Q_SCRIPTABLE QString scriptGetPanelGeometries();
    /** @brief Show an item's settings in the Effect/Composition Stack panel, as a click on it does: the effects of
     * a clip, a composition's parameters, or with mix=true the mix at the start of this clip. Selects the item. */
    Q_SCRIPTABLE bool scriptShowItemAssets(int itemId, bool mix);
    /** @name UI parity (scripting 6): read a panel's widgets and drive them like a person, with Qt events sent to the
     * widget (the system cursor and keyboard are not used). panel is a dock's objectName as in scriptGetPanelGeometries
     * ("effect_stack", "timeremap", "mixer", ...) or "main_window". A path is the list of child indexes from the
     * panel, "0/2/1", as scriptUiTree gives it; only visible widgets are listed, the indexes count hidden ones too. */
    ///@{
    /** @brief JSON array of the panel's visible widgets: path, class, name, text (field, label, button, list), tip,
     * checked, enabled, x/y/w/h in panel coordinates. */
    Q_SCRIPTABLE QString scriptUiTree(const QString &panel);
    /** @brief Type text into the field at path (or the first visible field inside it, e.g. a DragValue): select all,
     * key events per character, then Return when enter. Numbers in the locale's form, as the field shows them. */
    Q_SCRIPTABLE QVariantMap scriptUiType(const QString &panel, const QString &path, const QString &text, bool enter);
    /** @brief A left-button press and release at the widget's centre, sent after this call returns (a click may
     * open a modal dialog). */
    Q_SCRIPTABLE QVariantMap scriptUiClick(const QString &panel, const QString &path);
    /** @brief Trigger an action of the widget or of its menu (also sub-menus) by its text without '&', or its
     * objectName, after this call returns; the error lists the actions there are. */
    Q_SCRIPTABLE QVariantMap scriptUiTriggerAction(const QString &panel, const QString &path, const QString &actionText);
    /** @brief Open the panel and bring its tab to the front, as a click on the tab does. False when there is no such panel. */
    Q_SCRIPTABLE bool scriptUiShowPanel(const QString &panel);
    ///@}
    Q_SCRIPTABLE QVariantList scriptGetSubtitles();
    Q_SCRIPTABLE int scriptAddSubtitle(int startFrame, int endFrame, const QString &text, int layer = 0);
    Q_SCRIPTABLE bool scriptEditSubtitle(int subtitleId, const QString &newText);
    Q_SCRIPTABLE bool scriptMoveSubtitle(int subtitleId, int newStartFrame);
    Q_SCRIPTABLE bool scriptResizeSubtitle(int subtitleId, int newDuration, bool fromRight);
    Q_SCRIPTABLE bool scriptImportSubtitle(const QString &filePath, int offset, const QString &encoding);
    Q_SCRIPTABLE bool scriptDeleteSubtitle(int subtitleId);
    Q_SCRIPTABLE bool scriptExportSubtitles(const QString &filePath);
    Q_SCRIPTABLE bool scriptSpeechRecognition();
    Q_SCRIPTABLE QVariantList scriptGetSubtitleStyles(bool global);
    Q_SCRIPTABLE bool scriptSetSubtitleStyle(const QString &name, const QStringList &keys, const QStringList &values, bool global);
    Q_SCRIPTABLE bool scriptDeleteSubtitleStyle(const QString &name, bool global);
    Q_SCRIPTABLE bool scriptSetSubtitleStyleName(int subtitleId, const QString &styleName);
    Q_SCRIPTABLE int scriptGroupClips(const QList<int> &itemIds);
    Q_SCRIPTABLE bool scriptUngroupClips(int itemId);
    Q_SCRIPTABLE QVariantMap scriptGetGroupInfo(int itemId);
    Q_SCRIPTABLE bool scriptRemoveFromGroup(int itemId);
    Q_SCRIPTABLE QVariantMap scriptGetClipProxyStatus(const QString &binId);
    Q_SCRIPTABLE bool scriptSetClipProxy(const QString &binId, bool enabled);
    Q_SCRIPTABLE bool scriptDeleteClipProxy(const QString &binId);
    Q_SCRIPTABLE bool scriptRebuildClipProxy(const QString &binId);
    Q_SCRIPTABLE bool scriptRelinkBinClip(const QString &binId, const QString &newFilePath);
    Q_SCRIPTABLE bool scriptUndo(int steps = 1);
    Q_SCRIPTABLE bool scriptRedo(int steps = 1);
    Q_SCRIPTABLE QString scriptUndoStatus();
    /** @brief Undo stack state: {"index", "count", "clean", "group_open"}. Cheap; allowed inside a labelled batch
     *  (there an open group is not counted yet: index is the value before the group). */
    Q_SCRIPTABLE QVariantMap scriptGetUndoIndex();
    /** @brief The user's effect folder (created if missing): put gen_<name>.json shader effects here, then call
     *  scriptReloadEffects. Kdenlive also reads it at start, so projects using the effects open later. */
    Q_SCRIPTABLE QString scriptGetUserEffectsDir();
    /** @brief Load the ae_*.json / gen_*.json shader effects again and show them in the effect list, without a
     *  restart. Returns the ids loaded (new and changed ones included). */
    Q_SCRIPTABLE QStringList scriptReloadEffects();
    Q_SCRIPTABLE QVariantList scriptGetSelection();
    Q_SCRIPTABLE bool scriptSetSelection(const QList<int> &ids);
    Q_SCRIPTABLE bool scriptAddToSelection(int itemId, bool clear);
    Q_SCRIPTABLE bool scriptClearSelection();
    Q_SCRIPTABLE bool scriptSelectAll();
    Q_SCRIPTABLE bool scriptSelectCurrentTrack();
    Q_SCRIPTABLE bool scriptSelectItems(const QList<int> &trackIds, int startFrame, int endFrame);
    Q_SCRIPTABLE QString scriptImportAepPreset(const QString &aepFilePath, const QString &presetName);
    Q_SCRIPTABLE void scriptRender(const QString &url);

private:
    /** @brief The widget a scriptUi* panel name means: a dock, or the main window. */
    QWidget *scriptUiRoot(const QString &panel) const;
    MainWindow *m_win;
    int m_undoGroupDepth{0};
    /// Clip buffer of scriptCopyClips/scriptCutClips: the system clipboard is never touched.
    QString m_scriptClipboard;
};
