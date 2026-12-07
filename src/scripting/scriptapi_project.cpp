// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "bin/clipcreator.hpp"
#include "bin/projectfolder.h"
#include "bin/projectitemmodel.h"
#include "config-kdenlive.h"
#include "dialogs/renderwidget.h"
#include "effects/effectlist/view/effectlistwidget.hpp"
#include "effects/effectsrepository.hpp"
#include "renderpresets/renderpresetmodel.hpp"
#include "renderpresets/renderpresetrepository.hpp"
#include "scriptapi.h"
#include "scriptapi_helpers.h"
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QRegularExpression>
#include <QStandardPaths>
#include <mlt++/Mlt.h>

QString ScriptApi::scriptImportAepPreset(const QString &aepFilePath, const QString &presetName)
{
    QVector<AEEffectParade> parades = AepParser::parse(aepFilePath);
    if (parades.isEmpty()) {
        return QStringLiteral("ERROR: No effects found in %1").arg(aepFilePath);
    }
    QString name = presetName.isEmpty() ? QFileInfo(aepFilePath).completeBaseName() : presetName;
    QDomDocument doc = AepMapper::toEffectGroupXml(parades, name);
    if (doc.isNull()) {
        return QStringLiteral("ERROR: No supported effects could be mapped from %1").arg(name);
    }
    QString effectsDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/effects/");
    QDir dir(effectsDir);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    QString safeFileName = name;
    safeFileName.replace(QLatin1Char(' '), QLatin1Char('_'));
    safeFileName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")), QString());
    QString xmlPath = dir.absoluteFilePath(QStringLiteral("AE_%1.xml").arg(safeFileName));
    QFile outFile(xmlPath);
    if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return QStringLiteral("ERROR: Cannot write to %1").arg(xmlPath);
    }
    QTextStream stream(&outFile);
    stream << doc.toString();
    outFile.close();
    m_win->m_effectList2->reloadCustomEffect(xmlPath);
    m_win->m_effectList2->reloadEffectMenu(m_win->m_effectsMenu, m_win->m_effectActions);
    return xmlPath;
}

void ScriptApi::scriptRender(const QString &url)
{
    Q_UNUSED(url)
    m_win->slotRenderProject();
    m_win->m_renderWidget->slotPrepareExport(true);
}

bool ScriptApi::scriptRenderWithParams(const QString &outputFile, const QString &presetName, int inFrame, int outFrame, const QStringList &paramKeys,
                                       const QStringList &paramValues)
{
    // Older call: no overwrite of an existing file
    return scriptStartRender(presetName, outputFile, inFrame, outFrame, false, paramKeys, paramValues).value(QStringLiteral("ok")).toBool();
}

QVariantMap ScriptApi::scriptStartRender(const QString &presetName, const QString &outputFile, int inFrame, int outFrame, bool overwrite,
                                         const QStringList &paramKeys, const QStringList &paramValues)
{
    m_win->ensureRenderWidget();
    if (!m_win->m_renderWidget) {
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("no project is open")}};
    }
    return m_win->m_renderWidget->scriptStartRender(presetName, outputFile, inFrame, outFrame, overwrite, paramKeys, paramValues);
}

QVariantList ScriptApi::scriptGetRenderPresets()
{
    QVariantList list;
    auto &repo = RenderPresetRepository::get();
    for (const QString &name : repo->getAllPresets()) {
        std::unique_ptr<RenderPresetModel> &preset = repo->getPreset(name);
        list << QVariantMap{{QStringLiteral("name"), name},
                            {QStringLiteral("group"), preset->groupId()},
                            {QStringLiteral("extension"), preset->extension()},
                            {QStringLiteral("editable"), preset->editable()},
                            {QStringLiteral("error"), preset->error().isEmpty() ? preset->hardwareError() : preset->error()}};
    }
    return list;
}

QVariantList ScriptApi::scriptGetRenderJobs()
{
    return m_win->m_renderWidget ? m_win->m_renderWidget->scriptRenderJobs() : QVariantList();
}

QVariantMap ScriptApi::scriptAbortRenderJob(const QString &outputPath)
{
    const QString error = m_win->m_renderWidget ? m_win->m_renderWidget->scriptAbortJob(outputPath) : QStringLiteral("no render job writes %1").arg(outputPath);
    return {{QStringLiteral("ok"), error.isEmpty()}, {QStringLiteral("error"), error}};
}

QString ScriptApi::scriptNewProject(const QString &name)
{
    Q_UNUSED(name)
    // Kdenlive creates "untitled" projects; we trigger new file and return the name
    pCore->projectManager()->newFile(false);
    if (pCore->currentDoc()) {
        return pCore->currentDoc()->url().fileName();
    }
    return QString();
}

bool ScriptApi::scriptOpenProject(const QString &filePath)
{
    if (filePath.isEmpty()) return false;
    pCore->projectManager()->openFileFromScript(QUrl::fromLocalFile(filePath));
    return pCore->currentDoc() != nullptr;
}

namespace {
// The question "save your changes?" of ProjectManager::closeCurrentDocument, answered for a script: refuse, or
// with discard drop the changes (the document is no longer modified, so nothing asks).
QString scriptCloseCheck(bool discard)
{
    if (pCore->window() && pCore->window()->hasRunningTask()) {
        return QStringLiteral("refused: a task is running (e.g. a mask)");
    }
    KdenliveDoc *doc = pCore->currentDoc();
    if (doc && doc->isModified()) {
        if (!discard) {
            return QStringLiteral("refused: unsaved changes");
        }
        doc->setModified(false);
    }
    return QString();
}
} // namespace

QVariantMap ScriptApi::scriptNewProjectEx(bool discard)
{
    const QString refusal = scriptCloseCheck(discard);
    if (!refusal.isEmpty()) {
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), refusal}};
    }
    KdenliveDoc *before = pCore->currentDoc();
    pCore->projectManager()->newFile(false);
    KdenliveDoc *doc = pCore->currentDoc();
    if (!doc || doc == before) {
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Kdenlive did not create a new project")}};
    }
    return {{QStringLiteral("ok"), true}, {QStringLiteral("error"), QString()}, {QStringLiteral("name"), doc->url().fileName()}};
}

QVariantMap ScriptApi::scriptOpenProjectEx(const QString &filePath, bool discard)
{
    auto fail = [](const QString &message) { return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), message}}; };
    const QFileInfo info(filePath);
    if (filePath.isEmpty() || !info.isFile()) {
        return fail(QStringLiteral("file does not exist: %1").arg(filePath));
    }
    const QUrl url = QUrl::fromLocalFile(info.absoluteFilePath());
    if (info.suffix().compare(QLatin1String("kdenlive"), Qt::CaseInsensitive) != 0) {
        return fail(QStringLiteral("only .kdenlive files open from a script (extract an archive first): %1").arg(filePath));
    }
    KdenliveDoc *current = pCore->currentDoc();
    if (current && current->url() == url) {
        if (current->isModified() && !discard) {
            return fail(QStringLiteral("refused: unsaved changes"));
        }
        if (!current->isModified()) {
            return {{QStringLiteral("ok"), true}, {QStringLiteral("error"), QString()}, {QStringLiteral("path"), info.absoluteFilePath()}};
        }
        // discard on the open file: Kdenlive's own "Revert" (close without saving, open from disk, keep the lock);
        // not modified any more, so Revert does not ask
        current->setModified(false);
        pCore->projectManager()->slotRevert();
        KdenliveDoc *doc = pCore->currentDoc();
        if (!doc || doc->url() != url) {
            return fail(QStringLiteral("Kdenlive did not reopen %1").arg(filePath));
        }
        return {{QStringLiteral("ok"), true}, {QStringLiteral("error"), QString()}, {QStringLiteral("path"), info.absoluteFilePath()}};
    }
    const QString refusal = scriptCloseCheck(discard);
    if (!refusal.isEmpty()) {
        return fail(refusal);
    }
    pCore->projectManager()->openFileFromScript(url);
    KdenliveDoc *doc = pCore->currentDoc();
    if (!doc || doc->url() != url) {
        return fail(QStringLiteral("Kdenlive did not open %1").arg(filePath));
    }
    QVariantMap r{{QStringLiteral("ok"), true}, {QStringLiteral("error"), QString()}, {QStringLiteral("path"), info.absoluteFilePath()}};
    if (pCore->projectManager()->scriptedOpenSkippedAutosave()) {
        r[QStringLiteral("warning")] =
            QStringLiteral("an auto-saved version newer than the file exists and was not recovered; open the project from the window to recover it");
    }
    return r;
}

bool ScriptApi::scriptSaveProject()
{
    if (!pCore->currentDoc()) return false;
    // An untitled project would open the "Save As" file dialog, which blocks every D-Bus call.
    // Refuse instead: the caller gives a path with scriptSaveProjectAs.
    if (!pCore->currentDoc()->url().isValid() || pCore->currentDoc()->url().isEmpty()) return false;
    return pCore->projectManager()->saveFile();
}

bool ScriptApi::scriptSaveProjectAs(const QString &filePath)
{
    if (!pCore->currentDoc() || filePath.isEmpty()) return false;
    return pCore->projectManager()->saveFileAs(filePath);
}

bool ScriptApi::scriptBeginUndoGroup(const QString &label)
{
    if (!m_win->m_commandStack || !m_win->m_commandStack->activeStack()) return false;
    m_win->m_commandStack->activeStack()->beginMacro(label);
    ++m_undoGroupDepth;
    return true;
}

bool ScriptApi::scriptEndUndoGroup()
{
    if (m_undoGroupDepth <= 0 || !m_win->m_commandStack || !m_win->m_commandStack->activeStack()) return false;
    m_win->m_commandStack->activeStack()->endMacro();
    --m_undoGroupDepth;
    return true;
}

bool ScriptApi::scriptUndo(int steps)
{
    // QUndoStack must not undo while a macro is being recorded
    if (m_undoGroupDepth > 0) return false;
    if (!m_win->m_commandStack || !m_win->m_commandStack->activeStack()) return false;
    int done = 0;
    for (int i = 0; i < steps; ++i) {
        if (!m_win->m_commandStack->activeStack()->canUndo()) break;
        m_win->m_commandStack->activeStack()->undo();
        ++done;
    }
    return done > 0;
}

bool ScriptApi::scriptRedo(int steps)
{
    if (m_undoGroupDepth > 0) return false;
    if (!m_win->m_commandStack || !m_win->m_commandStack->activeStack()) return false;
    int done = 0;
    for (int i = 0; i < steps; ++i) {
        if (!m_win->m_commandStack->activeStack()->canRedo()) break;
        m_win->m_commandStack->activeStack()->redo();
        ++done;
    }
    return done > 0;
}

QString ScriptApi::scriptUndoStatus()
{
    if (!m_win->m_commandStack || !m_win->m_commandStack->activeStack()) {
        return QStringLiteral("can_undo=false;can_redo=false;undo_text=;redo_text=;index=0;count=0");
    }
    auto *stack = m_win->m_commandStack->activeStack();
    return QStringLiteral("can_undo=%1;can_redo=%2;undo_text=%3;redo_text=%4;index=%5;count=%6")
        .arg(stack->canUndo() ? QStringLiteral("true") : QStringLiteral("false"), stack->canRedo() ? QStringLiteral("true") : QStringLiteral("false"),
             stack->undoText(), stack->redoText(), QString::number(stack->index()), QString::number(stack->count()));
}

QString ScriptApi::scriptGetUserEffectsDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/effects");
    QDir().mkpath(dir);
    return dir;
}

QStringList ScriptApi::scriptReloadEffects()
{
    const QStringList ids = EffectsRepository::get()->loadAeJsonEffects();
    if (m_win->m_effectList2) {
        m_win->m_effectList2->reloadJsonEffects(ids);
    }
    return ids;
}

QVariantMap ScriptApi::scriptGetUndoIndex()
{
    QVariantMap v;
    auto *stack = m_win->m_commandStack ? m_win->m_commandStack->activeStack() : nullptr;
    v[QStringLiteral("index")] = stack ? stack->index() : 0;
    v[QStringLiteral("count")] = stack ? stack->count() : 0;
    v[QStringLiteral("clean")] = stack ? stack->isClean() : true;
    v[QStringLiteral("group_open")] = m_undoGroupDepth > 0;
    v[QStringLiteral("modified")] = pCore->currentDoc() ? pCore->currentDoc()->isModified() : false; // unsaved changes (title bar *)
    return v;
}

QString ScriptApi::scriptGetProjectName()
{
    if (!pCore->currentDoc()) return QString();
    return pCore->currentDoc()->url().fileName();
}

QString ScriptApi::scriptGetProjectPath()
{
    if (!pCore->currentDoc()) return QString();
    return pCore->currentDoc()->url().toLocalFile();
}

double ScriptApi::scriptGetProjectFps()
{
    return pCore->getCurrentFps();
}

int ScriptApi::scriptGetProjectResolutionWidth()
{
    if (!pCore->currentDoc()) return 0;
    return pCore->currentDoc()->width();
}

int ScriptApi::scriptGetProjectResolutionHeight()
{
    if (!pCore->currentDoc()) return 0;
    return pCore->currentDoc()->height();
}

QString ScriptApi::scriptGetProjectProperty(const QString &key)
{
    if (!pCore->currentDoc()) return QString();
    return pCore->currentDoc()->getDocumentProperty(key);
}

bool ScriptApi::scriptSetProjectProperty(const QString &key, const QString &value)
{
    if (!pCore->currentDoc()) return false;
    pCore->currentDoc()->setDocumentProperty(key, value);
    return true;
}

bool ScriptApi::scriptSetProjectProfile(int width, int height, int fpsNum, int fpsDen)
{
    if (!pCore->currentDoc()) return false;
    if (width <= 0 || height <= 0 || fpsNum <= 0 || fpsDen <= 0) return false;

    // Create a ProfileParam with the requested parameters
    std::unique_ptr<ProfileParam> newProfile(new ProfileParam(width, height, fpsNum, fpsDen, width, height, // display aspect ratio (square pixels assumed)
                                                              1, 1,                                         // sample aspect ratio
                                                              709,                                          // colorspace (ITU-R 709)
                                                              false                                         // progressive (not interlaced)
                                                              ));
    newProfile->m_description = QStringLiteral("%1x%2 %3/%4fps").arg(width).arg(height).arg(fpsNum).arg(fpsDen);

    // Try to find matching existing profile
    QString matchingPath = ProfileRepository::get()->findMatchingProfile(newProfile.get());

    if (matchingPath.isEmpty()) {
        // Save as custom profile
        matchingPath = ProfileRepository::get()->saveProfile(newProfile.get());
    }

    if (matchingPath.isEmpty()) return false;

    pCore->setCurrentProfile(matchingPath);
    pCore->currentDoc()->resetProfile(true);
    return true;
}

QStringList ScriptApi::scriptImportMedia(const QStringList &filePaths, const QString &folderId)
{
    QStringList binIds;
    if (!pCore->currentDoc()) return binIds;

    auto model = pCore->projectItemModel();
    QString folder = folderId;
    if (folder == QStringLiteral("-1")) {
        folder = model->getRootFolder()->clipId();
    }

    for (const QString &path : filePaths) {
        // Check if clip already exists in bin
        QStringList existing = model->getClipByUrl(QFileInfo(path));
        if (!existing.isEmpty()) {
            binIds.append(existing.first());
            continue;
        }
        // Import new clip
        ClipCreator::createClipFromFile(path, folder, model);
        // Clip creation is asynchronous: pump the event loop until the clip shows up (max 10 s).
        QStringList newIds = model->getClipByUrl(QFileInfo(path));
        QElapsedTimer waited;
        waited.start();
        while (newIds.isEmpty() && waited.elapsed() < 10000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            newIds = model->getClipByUrl(QFileInfo(path));
        }
        if (!newIds.isEmpty()) {
            binIds.append(newIds.first());
        }
    }
    return binIds;
}

QString ScriptApi::scriptCreateFolder(const QString &name, const QString &parentId)
{
    if (!pCore->currentDoc()) return QString();

    auto model = pCore->projectItemModel();
    QString parent = parentId;
    if (parent == QStringLiteral("-1")) {
        parent = model->getRootFolder()->clipId();
    }

    QString newId;
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    if (model->requestAddFolder(newId, name, parent, undo, redo)) {
        pCore->pushUndo(undo, redo, i18n("Create folder"));
        return newId;
    }
    return QString();
}

int ScriptApi::scriptGetProjectDuration()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return 0;
    return timeline->model()->duration();
}

int ScriptApi::scriptGetProjectAudioSampleRate()
{
    if (!pCore->currentDoc()) return 0;
    // MLT profiles do not store audio sample rate (sample_aspect_num() is SAR, not audio).
    // Kdenlive uses 48000 Hz as the default audio sample rate for capture and processing.
    // Return the capture sample rate from settings, which defaults to 48000.
    return KdenliveSettings::audiocapturesamplerate();
}

void ScriptApi::scriptSeek(int frame)
{
    if (m_win->m_projectMonitor) {
        m_win->m_projectMonitor->slotSeek(frame);
    }
}

int ScriptApi::scriptGetPosition()
{
    if (m_win->m_projectMonitor) {
        return m_win->m_projectMonitor->position();
    }
    return -1;
}

void ScriptApi::scriptPlay()
{
    if (pCore->monitorManager()) {
        pCore->monitorManager()->slotPlay();
    }
}

void ScriptApi::scriptPause()
{
    if (pCore->monitorManager()) {
        pCore->monitorManager()->slotPause();
    }
}

// TODO removed — using verified getItemsInRange API
int ScriptApi::scriptGoToNextEdit()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return -1;

    int currentPos = pCore->getMonitorPosition();
    int nextEdit = -1;
    auto model = timeline->model();

    // Iterate all tracks (video + audio)
    QList<int> allTracks;
    allTracks.append(model->getTracksIds(false)); // video
    allTracks.append(model->getTracksIds(true));  // audio
    for (int tid : allTracks) {
        std::unordered_set<int> clipIds = model->getItemsInRange(tid, 0, -1, false);
        for (int cid : clipIds) {
            if (!model->isClip(cid)) continue;
            int pos = model->getClipPosition(cid);
            int endPos = pos + model->getClipPlaytime(cid);

            if (pos > currentPos && (nextEdit < 0 || pos < nextEdit)) {
                nextEdit = pos;
            }
            if (endPos > currentPos && (nextEdit < 0 || endPos < nextEdit)) {
                nextEdit = endPos;
            }
        }
    }

    if (nextEdit >= 0) {
        pCore->seekMonitor(Kdenlive::ProjectMonitor, nextEdit);
    }
    return nextEdit;
}

int ScriptApi::scriptGoToPreviousEdit()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return -1;

    int currentPos = pCore->getMonitorPosition();
    int prevEdit = -1;
    auto model = timeline->model();

    QList<int> allTracks;
    allTracks.append(model->getTracksIds(false));
    allTracks.append(model->getTracksIds(true));
    for (int tid : allTracks) {
        std::unordered_set<int> clipIds = model->getItemsInRange(tid, 0, -1, false);
        for (int cid : clipIds) {
            if (!model->isClip(cid)) continue;
            int pos = model->getClipPosition(cid);
            int endPos = pos + model->getClipPlaytime(cid);

            if (pos < currentPos && pos > prevEdit) {
                prevEdit = pos;
            }
            if (endPos < currentPos && endPos > prevEdit) {
                prevEdit = endPos;
            }
        }
    }

    if (prevEdit >= 0) {
        pCore->seekMonitor(Kdenlive::ProjectMonitor, prevEdit);
    }
    return prevEdit;
}

QVariantList ScriptApi::scriptDetectScenes(const QString &binClipId, double threshold, int minDuration)
{
    QVariantList result;

    // 1. Get clip from bin by ID
    auto clip = pCore->projectItemModel()->getClipByBinID(binClipId);
    if (!clip) {
        qWarning() << "scriptDetectScenes: clip not found:" << binClipId;
        return result;
    }

    // 2. Get source file path
    QString sourceUrl = clip->url();
    if (sourceUrl.isEmpty()) {
        qWarning() << "scriptDetectScenes: clip has no source URL";
        return result;
    }

    // 3. Build FFmpeg command (from SceneSplitTask logic)
    QString ffmpegPath = KdenliveSettings::ffmpegpath();
    QStringList args;
    args << QStringLiteral("-y") << QStringLiteral("-loglevel") << QStringLiteral("info") << QStringLiteral("-i") << sourceUrl << QStringLiteral("-filter:v")
         << QStringLiteral("select='gt(scene,%1)',showinfo").arg(threshold) << QStringLiteral("-vsync") << QStringLiteral("vfr") << QStringLiteral("-f")
         << QStringLiteral("null") << QStringLiteral("-");

    // 4. Run FFmpeg synchronously
    QProcess process;
    process.start(ffmpegPath, args);
    process.waitForFinished(-1);

    // 5. Parse output for scene-change timestamps
    QString output = process.readAllStandardError();
    QStringList lines = output.split(QLatin1Char('\n'));

    double fps = pCore->getCurrentFps();
    QList<double> timestamps;

    for (const QString &line : lines) {
        if (line.contains(QStringLiteral("[Parsed_showinfo"))) {
            int pos = line.indexOf(QStringLiteral("pts_time:"));
            if (pos > -1) {
                QString timeStr = line.mid(pos + 9);
                int endPos = timeStr.indexOf(QLatin1Char(' '));
                if (endPos > -1) {
                    timeStr = timeStr.left(endPos);
                }
                bool ok;
                double time = timeStr.toDouble(&ok);
                if (ok) {
                    if (minDuration > 0 && !timestamps.isEmpty()) {
                        double minSecs = minDuration / fps;
                        if (time - timestamps.last() < minSecs) {
                            continue;
                        }
                    }
                    timestamps.append(time);
                }
            }
        }
    }

    // 6. Convert to QVariantList for D-Bus serialization
    for (double t : timestamps) {
        result.append(t);
    }

    return result;
}

bool ScriptApi::scriptFillFrame(int clipId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->isClip(clipId)) return false;

    // Get bin clip to read source resolution
    const QString binId = timeline->model()->getClipBinId(clipId);
    auto binClip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!binClip) return false;

    const QSize srcSize = binClip->frameSize();
    const int srcW = srcSize.width();
    const int srcH = srcSize.height();
    if (srcW <= 0 || srcH <= 0) return false;

    // Project resolution
    const int projW = pCore->getCurrentProfile()->width();
    const int projH = pCore->getCurrentProfile()->height();

    // Already matches — no fill needed
    if (srcW == projW && srcH == projH) return true;

    // Scale-to-fill: uniform scale so the smaller dimension fills the frame
    const double scale = qMax(double(projW) / srcW, double(projH) / srcH);
    const int w = qRound(srcW * scale);
    const int h = qRound(srcH * scale);
    const int x = (projW - w) / 2;
    const int y = (projH - h) / 2;

    const QString rect = QStringLiteral("%1 %2 %3 %4 1").arg(x).arg(y).arg(w).arg(h);

    // Apply qtblend effect with calculated rect
    QMap<QString, QString> params;
    params.insert(QStringLiteral("rect"), rect);
    params.insert(QStringLiteral("distort"), QStringLiteral("1"));

    auto stack = timeline->model()->getClipEffectStackModel(clipId);
    if (!stack) return false;
    return stack->appendEffect(QStringLiteral("qtblend"), false, params);
}

QString ScriptApi::scriptRenderBinFrame(const QString &binId, int frame, int width, int height, const QString &outputPath)
{
    // 1. Get clip from bin
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) {
        qWarning() << "scriptRenderBinFrame: clip not found:" << binId;
        return QString();
    }

    QString sourceUrl = clip->url();
    if (sourceUrl.isEmpty()) {
        qWarning() << "scriptRenderBinFrame: clip has no source URL";
        return QString();
    }

    // 2. Create producer and render frame
    Mlt::Producer producer(pCore->getProjectProfile(), sourceUrl.toUtf8().constData());
    if (!producer.is_valid()) {
        qWarning() << "scriptRenderBinFrame: invalid producer for" << sourceUrl;
        return QString();
    }

    QImage img = KThumb::getFrame(&producer, frame, width, height);
    if (img.isNull()) {
        qWarning() << "scriptRenderBinFrame: got null image";
        return QString();
    }

    // 3. Scale to requested size (aspect-preserving) and save
    if (img.width() != width || img.height() != height) {
        img = img.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    if (!img.save(outputPath, "JPEG", 90)) {
        qWarning() << "scriptRenderBinFrame: failed to save" << outputPath;
        return QString();
    }

    return outputPath;
}

QString ScriptApi::scriptRenderTimelineFrame(int frame, int width, int height, const QString &outputPath)
{
    // 1. Get the timeline tractor (composited producer with all tracks, effects, transitions)
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) {
        qWarning() << "scriptRenderTimelineFrame: no active timeline";
        return QString();
    }

    Mlt::Tractor *tractor = timeline->model()->tractor();
    if (!tractor || !tractor->is_valid()) {
        qWarning() << "scriptRenderTimelineFrame: invalid tractor";
        return QString();
    }

    // 2. Render the composited frame
    QImage img = KThumb::getFrame(tractor, frame, width, height);
    if (img.isNull()) {
        qWarning() << "scriptRenderTimelineFrame: got null image";
        return QString();
    }

    // 3. Scale and save
    if (img.width() != width || img.height() != height) {
        img = img.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    if (!img.save(outputPath, "JPEG", 90)) {
        qWarning() << "scriptRenderTimelineFrame: failed to save" << outputPath;
        return QString();
    }

    return outputPath;
}

QString ScriptApi::scriptCaptureWindow(int maxSize, const QString &outputPath)
{
    QPixmap pixmap = m_win->grab();
    if (pixmap.isNull()) {
        qWarning() << "scriptCaptureWindow: grab() returned null";
        return QString();
    }

    QImage img = pixmap.toImage();
    if (img.isNull()) {
        qWarning() << "scriptCaptureWindow: toImage() returned null";
        return QString();
    }

    if (maxSize > 0 && (img.width() > maxSize || img.height() > maxSize)) {
        img = img.scaled(maxSize, maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    if (!img.save(outputPath, "JPEG", 90)) {
        qWarning() << "scriptCaptureWindow: failed to save" << outputPath;
        return QString();
    }

    return outputPath;
}

QString ScriptApi::scriptCreateSequence(const QString &name, int audioTracks, int videoTracks, const QString &parentFolder)
{
    if (!pCore->currentDoc()) return QStringLiteral("-1");

    int aTracks = (audioTracks <= 0) ? KdenliveSettings::audiotracks() : audioTracks;
    int vTracks = (videoTracks <= 0) ? KdenliveSettings::videotracks() : videoTracks;

    Fun undo = []() { return true; };
    Fun redo = []() { return true; };

    QString binId = ClipCreator::createPlaylistClipWithUndo(name, {aTracks, vTracks}, parentFolder, pCore->projectItemModel(), undo, redo);

    if (binId != QStringLiteral("-1")) {
        pCore->pushUndo(undo, redo, i18n("Create sequence"));
    }
    return binId;
}

QVariantList ScriptApi::scriptGetSequences()
{
    KdenliveDoc *project = pCore->currentDoc();
    if (!project) return {};
    QList<QUuid> uuids = project->getTimelinesUuids();
    QUuid activeUuid;
    if (m_win->getCurrentTimeline()) {
        activeUuid = m_win->getCurrentTimeline()->getUuid();
    }
    QVariantList result;
    for (const QUuid &uuid : uuids) {
        auto model = project->getTimeline(uuid, true);
        if (!model) continue;
        QVariantMap m;
        m[QStringLiteral("uuid")] = uuid.toString(QUuid::WithoutBraces);
        m[QStringLiteral("name")] = model->tractor() ? QString(model->tractor()->get("kdenlive:clipname")) : QString();
        m[QStringLiteral("duration")] = model->duration();
        m[QStringLiteral("tracks")] = model->getTracksCount();
        m[QStringLiteral("active")] = (uuid == activeUuid);
        result.append(m);
    }
    return result;
}

QVariantMap ScriptApi::scriptGetActiveSequence()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return {};
    KdenliveDoc *project = pCore->currentDoc();
    if (!project) return {};
    QUuid uuid = timeline->getUuid();
    auto model = timeline->model();
    QVariantMap m;
    m[QStringLiteral("uuid")] = uuid.toString(QUuid::WithoutBraces);
    m[QStringLiteral("name")] = model->tractor() ? QString(model->tractor()->get("kdenlive:clipname")) : QString();
    m[QStringLiteral("duration")] = model->duration();
    m[QStringLiteral("tracks")] = model->getTracksCount();
    return m;
}

bool ScriptApi::scriptSetActiveSequence(const QString &uuid)
{
    QUuid targetUuid = QUuid::fromString(uuid);
    if (targetUuid.isNull()) return false;
    // First try to raise an already-open tab
    if (m_win->raiseTimeline(targetUuid)) {
        return true;
    }
    // Tab not open — find the bin clip for m_win sequence and open it
    KdenliveDoc *project = pCore->currentDoc();
    if (!project) return false;
    // Search all bin clips for one matching m_win UUID
    auto binModel = pCore->projectItemModel();
    std::vector<QString> allIds = binModel->getAllClipIds();
    for (const QString &binId : allIds) {
        auto clip = binModel->getClipByBinID(binId);
        if (clip && clip->getSequenceUuid() == targetUuid) {
            return pCore->projectManager()->openTimeline(binId, -1, targetUuid, -1);
        }
    }
    return false;
}

QVariantMap ScriptApi::scriptGetZone()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return {};
    QVariantMap m;
    m[QStringLiteral("zoneIn")] = timeline->controller()->zoneIn();
    m[QStringLiteral("zoneOut")] = timeline->controller()->zoneOut();
    return m;
}

bool ScriptApi::scriptSetZone(int inFrame, int outFrame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    timeline->controller()->setZone(QPoint(inFrame, outFrame), true);
    return true;
}

bool ScriptApi::scriptSetZoneIn(int inFrame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    timeline->controller()->setZoneIn(inFrame);
    return true;
}

bool ScriptApi::scriptSetZoneOut(int outFrame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    timeline->controller()->setZoneOut(outFrame);
    return true;
}

bool ScriptApi::scriptExtractZone(int inFrame, int outFrame, bool liftOnly)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    timeline->controller()->extractZone(QPoint(inFrame, outFrame), liftOnly);
    return true;
}

QString ScriptApi::scriptCreateColorClip(const QString &name, const QString &color, int durationFrames, const QString &folderId)
{
    if (durationFrames <= 0 || !pCore->projectItemModel()) return QStringLiteral("-1");
    // MLT wants 0xRRGGBBAA
    QString mlt;
    static const QRegularExpression hex8(QStringLiteral("^(#|0x)([0-9a-fA-F]{8})$"));
    const auto m = hex8.match(color.trimmed());
    if (m.hasMatch()) {
        mlt = QStringLiteral("0x") + m.captured(2).toLower(); // #RRGGBBAA (CSS order) and 0xRRGGBBAA
    } else {
        const QColor c = QColor::fromString(color.trimmed());
        if (!c.isValid()) return QStringLiteral("-1");
        mlt = QStringLiteral("0x%1%2").arg(c.name(QColor::HexRgb).mid(1)).arg(c.alpha(), 2, 16, QLatin1Char('0'));
    }
    auto model = pCore->projectItemModel();
    QString folder = folderId;
    if (folder.isEmpty() || folder == QLatin1String("-1")) {
        folder = model->getRootFolder()->clipId();
    } else if (!model->getFolderByBinId(folder)) {
        return QStringLiteral("-1");
    }
    return ClipCreator::createColorClip(mlt, durationFrames, name.isEmpty() ? i18n("Color Clip") : name, folder, model);
}

QVariantMap ScriptApi::scriptGetVersion()
{
    QVariantMap v;
    v[QStringLiteral("kdenlive")] = QStringLiteral(KDENLIVE_VERSION);
    v[QStringLiteral("mlt")] = QString::fromLatin1(mlt_version_get_string());
    v[QStringLiteral("qt")] = QString::fromLatin1(qVersion());
    v[QStringLiteral("scripting")] = 6; // 2: scriptBatch, scriptCreateColorClip, scriptGetVersion; 3: $ref and expect in scriptBatch; 4: scriptGetUndoIndex;
                                        // 5: render queue (scriptStartRender, jobs, abort, presets as maps), scriptReloadEffects;
                                        // 6: scriptShowItemAssets, scriptUi* (UI parity), animated params set as keys and shown in the panel
    return v;
}
