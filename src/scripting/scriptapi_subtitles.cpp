// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scriptapi.h"
#include "scriptapi_helpers.h"

QVariantList ScriptApi::scriptGetSubtitles()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return {};
    if (!timeline->model()->hasSubtitleModel()) return {};
    auto subModel = timeline->model()->getSubtitleModel();
    double fps = pCore->getCurrentFps();
    auto allSubs = subModel->getAllSubtitles();
    QVariantList result;
    for (const auto &sub : allSubs) {
        int layer = sub.first.first;
        GenTime start = sub.first.second;
        const SubtitleEvent &event = sub.second;
        QVariantMap m;
        m[QStringLiteral("id")] = subModel->getIdForStartPos(layer, start);
        m[QStringLiteral("layer")] = layer;
        m[QStringLiteral("startFrame")] = start.frames(fps);
        m[QStringLiteral("endFrame")] = event.endTime().frames(fps);
        m[QStringLiteral("text")] = event.text();
        m[QStringLiteral("styleName")] = event.styleName();
        result.append(m);
    }
    return result;
}

int ScriptApi::scriptAddSubtitle(int startFrame, int endFrame, const QString &text, int layer)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return -1;
    bool created = false;
    if (!timeline->model()->hasSubtitleModel()) {
        timeline->model()->createSubtitleModel();
        created = true;
    }
    auto subModel = timeline->model()->getSubtitleModel();
    if (created) {
        // Ensure QML view is connected to the new subtitle model
        pCore->subtitleWidget()->setModel(subModel);
        timeline->connectSubtitleModel(true);
        KdenliveSettings::setShowSubtitles(true);
    }
    double fps = pCore->getCurrentFps();
    GenTime startPos(startFrame, fps);
    GenTime endPos(endFrame, fps);
    SubtitleEvent event(true, endPos, subModel->getLayerDefaultStyle(layer), QString(), 0, 0, 0, QString(), text);
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    if (subModel->addSubtitle({layer, startPos}, event, undo, redo)) {
        pCore->pushUndo(undo, redo, i18n("Add subtitle"));
        // Force QML DelegateModel to pick up the new row
        Q_EMIT subModel->layoutChanged();
        return subModel->getIdForStartPos(layer, startPos);
    }
    return -1;
}

bool ScriptApi::scriptEditSubtitle(int subtitleId, const QString &newText)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->hasSubtitleModel()) return false;
    return timeline->model()->getSubtitleModel()->editSubtitle(subtitleId, newText);
}

bool ScriptApi::scriptMoveSubtitle(int subtitleId, int newStartFrame)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->hasSubtitleModel()) return false;
    auto subModel = timeline->model()->getSubtitleModel();
    double fps = pCore->getCurrentFps();
    GenTime newPos(newStartFrame, fps);
    int layer = subModel->getLayerForId(subtitleId);
    return subModel->moveSubtitle(subtitleId, layer, newPos, true, true);
}

bool ScriptApi::scriptResizeSubtitle(int subtitleId, int newDuration, bool fromRight)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->hasSubtitleModel()) return false;
    return timeline->model()->getSubtitleModel()->requestResize(subtitleId, newDuration, fromRight);
}

bool ScriptApi::scriptImportSubtitle(const QString &filePath, int offset, const QString &encoding)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!QFile::exists(filePath)) return false;
    bool created = false;
    if (!timeline->model()->hasSubtitleModel()) {
        timeline->model()->createSubtitleModel();
        created = true;
    }
    auto subModel = timeline->model()->getSubtitleModel();
    if (created) {
        pCore->subtitleWidget()->setModel(subModel);
        timeline->connectSubtitleModel(true);
        KdenliveSettings::setShowSubtitles(true);
    }
    double fps = pCore->getCurrentFps();
    QByteArray enc = encoding.isEmpty() ? QByteArrayLiteral("UTF-8") : encoding.toUtf8();
    subModel->importSubtitle(filePath, offset, true, fps, fps, enc);
    return true;
}

bool ScriptApi::scriptDeleteSubtitle(int subtitleId)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->hasSubtitleModel()) return false;
    return timeline->model()->getSubtitleModel()->removeSubtitle(subtitleId);
}

bool ScriptApi::scriptExportSubtitles(const QString &filePath)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model() || !timeline->model()->hasSubtitleModel()) return false;
    auto subModel = timeline->model()->getSubtitleModel();
    int ix = pCore->currentDoc()->getSequenceProperty(timeline->model()->uuid(), QStringLiteral("kdenlive:activeSubtitleIndex"), QStringLiteral("0")).toInt();
    subModel->copySubtitle(filePath, ix, false, false);
    return QFile::exists(filePath);
}

bool ScriptApi::scriptSpeechRecognition()
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->controller()) return false;
    m_win->slotSpeechRecognition();
    return true;
}

QVariantList ScriptApi::scriptGetSubtitleStyles(bool global)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return {};
    if (!timeline->model()->hasSubtitleModel()) return {};
    auto subModel = timeline->model()->getSubtitleModel();
    const auto &styles = subModel->getAllSubtitleStyles(global);
    QVariantList result;
    for (const auto &pair : styles) {
        result.append(subtitleStyleToMap(pair.first, pair.second));
    }
    return result;
}

bool ScriptApi::scriptSetSubtitleStyle(const QString &name, const QStringList &keys, const QStringList &values, bool global)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->hasSubtitleModel()) return false;
    auto subModel = timeline->model()->getSubtitleModel();

    // Start from existing style or defaults
    const auto &styles = subModel->getAllSubtitleStyles(global);
    SubtitleStyle style;
    auto it = styles.find(name);
    if (it != styles.end()) {
        style = it->second;
    }

    applyStyleOverrides(style, keys, values);
    subModel->setSubtitleStyle(name, style, global);
    Q_EMIT subModel->layoutChanged();
    return true;
}

bool ScriptApi::scriptDeleteSubtitleStyle(const QString &name, bool global)
{
    if (name == QLatin1String("Default")) return false;
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->hasSubtitleModel()) return false;
    auto subModel = timeline->model()->getSubtitleModel();
    subModel->deleteSubtitleStyle(name, global);
    Q_EMIT subModel->layoutChanged();
    return true;
}

bool ScriptApi::scriptSetSubtitleStyleName(int subtitleId, const QString &styleName)
{
    auto timeline = m_win->getCurrentTimeline();
    if (!timeline || !timeline->model()) return false;
    if (!timeline->model()->hasSubtitleModel()) return false;
    auto subModel = timeline->model()->getSubtitleModel();
    subModel->setStyleName(subtitleId, styleName);
    Q_EMIT subModel->layoutChanged();
    return true;
}
