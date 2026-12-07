// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "assets/assetpanel.hpp"
#include "assets/keyframes/model/keyframemodel.hpp"
#include "assets/keyframes/model/keyframemodellist.hpp"
#include "assets/model/assetparametermodel.hpp"
#include "audiomixer/mixermanager.hpp"
#include "bin/bin.h"
#include "bin/bincommands.h"
#include "bin/clipcreator.hpp"
#include "bin/generators/generators.h"
#include "bin/mediabrowser.h"
#include "bin/model/subtitlemodel.hpp"
#include "bin/projectclip.h"
#include "bin/projectfolder.h"
#include "bin/projectitemmodel.h"
#include "core.h"
#include "dialogs/clipcreationdialog.h"
#include "dialogs/clipjobmanager.h"
#include "dialogs/renderwidget.h"
#include "dialogs/settings/kdenlivesettingsdialog.h"
#include "dialogs/subtitleedit.h"
#include "dialogs/wizard.h"
#include "doc/docundostack.hpp"
#include "doc/kdenlivedoc.h"
#include "doc/kthumb.h"
#include "effects/aepmapper.hpp"
#include "effects/aepparser.hpp"
#include "effects/effectbasket.h"
#include "effects/effectlist/view/effectlistwidget.hpp"
#include "effects/effectstack/model/effectitemmodel.hpp"
#include "effects/effectstack/model/effectstackmodel.hpp"
#include "jobs/audiolevels/audiolevelstask.h"
#include "jobs/customjobtask.h"
#include "jobs/scenesplittask.h"
#include "jobs/speedtask.h"
#include "jobs/stabilizetask.h"
#include "jobs/transcodetask.h"
#include "kddocksetup.h"
#include "kdenlivesettings.h"
#include "layouts/layoutmanagement.h"
#include "library/librarywidget.h"
#include "mainwindow.h"
#include "render/renderrequest.h"
#include "render/renderserver.h"
#include <KEditToolBar>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUndoGroup>
#include <QUndoStack>
#ifndef NODBUS
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#endif
#include "bin/model/markerlistmodel.hpp"
#include "dialogs/markerdialog.h"
#include "dialogs/textbasededit.h"
#include "dialogs/timeremap.h"
#include "effects/effectsrepository.hpp"
#include "filefilter.h"

/** @brief Id checks for slots: an invalid id makes the timeline model throw (std::out_of_range) and kills the program. */
inline bool scriptIsClipId(const std::shared_ptr<TimelineItemModel> &m, int id)
{
    return m && id >= 0 && m->isClip(id);
}
inline bool scriptIsTrackId(const std::shared_ptr<TimelineItemModel> &m, int id)
{
    return m && id >= 0 && m->isTrack(id);
}
inline bool scriptIsItemId(const std::shared_ptr<TimelineItemModel> &m, int id)
{
    return m && id >= 0 && (m->isClip(id) || m->isComposition(id));
}

/**
 * @brief Change a parameter the way the UI does: one entry on the undo stack, model and panel notified.
 *  * Extra pairs (name, old value, new value) are changed in the same step (used for "disable").
 */
/** @brief The keyframe model of an animated parameter, or nullptr (not animated, or no such parameter). */
inline KeyframeModel *scriptKeyModel(const std::shared_ptr<AssetParameterModel> &asset, const QString &name)
{
    auto list = asset->getKeyframeModel();
    const QModelIndex ix = asset->getParamIndexFromName(name);
    return list && ix.isValid() ? list->getKeyModel(QPersistentModelIndex(ix)) : nullptr;
}

/** @brief A plain value for an animated parameter in Kdenlive's own form, "<first frame>=value".
 * A plain number goes into MLT as a double and the keyframe model (what the effect panel draws) never sees it;
 * the panel itself always writes keyframes. Other values are returned unchanged. */
/** @brief The number a parameter holds at its first key: "0.5", "0=0.5" and "12~=0.5;40=1" all give 0.5.
 *  Animated parameters are stored as keys: Kdenlive's panel and scriptSetParamUndoable write "in=value". */
inline double scriptFirstNumber(const QString &value, double fallback = 0.0)
{
    QString v = value.section(QLatin1Char(';'), 0, 0).trimmed();
    const int eq = v.indexOf(QLatin1Char('='));
    if (eq >= 0) v = v.mid(eq + 1).trimmed();
    bool ok = false;
    const double d = v.toDouble(&ok);
    return ok ? d : fallback;
}

inline QString scriptKeyedValue(const std::shared_ptr<AssetParameterModel> &asset, const QString &name, const QString &value)
{
    if (value.isEmpty() || value.contains(QLatin1Char('=')) || !scriptKeyModel(asset, name)) {
        return value;
    }
    const QModelIndex ix = asset->getParamIndexFromName(name);
    const int in = asset->data(ix, AssetParameterModel::RelativePosRole).toBool() ? 0 : asset->data(ix, AssetParameterModel::ParentInRole).toInt();
    return QStringLiteral("%1=%2").arg(in).arg(value);
}

/** @brief After a direct set, rebuild the parameter's keyframes from its value so the panel shows it. */
inline void scriptResyncKeyframes(const std::shared_ptr<AssetParameterModel> &asset, const QString &name)
{
    if (KeyframeModel *km = scriptKeyModel(asset, name)) {
        km->resyncFromAsset();
    }
}

/** @brief The names of the animated parameters of an effect (those of its keyframe list). */
inline QStringList scriptAnimatedNames(const std::shared_ptr<AssetParameterModel> &asset)
{
    QStringList names;
    if (auto list = asset->getKeyframeModel()) {
        for (const auto &param : list->getAllParameters()) {
            names << asset->data(param.first, AssetParameterModel::NameRole).toString();
        }
    }
    return names;
}

/** @brief Keyframes at the same positions in every animated parameter of the effect, as one undo entry, before a call
 *  that changes keyframes through the keyframe list. An effect keyed one parameter at a time (older builds of this
 *  API wrote set_clip_transform into rect alone) has gaps, and the list throws on a parameter without the keyframe. */
inline void scriptAlignKeysUndoable(const std::shared_ptr<KeyframeModelList> &list)
{
    if (!list) return;
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    if (list->alignKeyframes(undo, redo)) {
        pCore->pushUndo(undo, redo, i18n("Align keyframes"));
    }
}

/** @brief Change parameters the way the UI does: one entry on the undo stack, model and panel notified.
 *  Extra pairs (name, new value) are changed in the same step (used for "disable"). When an animated parameter is
 *  written, every animated parameter of the effect gets keyframes at the positions any of them has (Kdenlive keeps
 *  them equal; a trim takes the positions of one parameter for all), and undo gives all of them back. */
inline bool scriptSetParamUndoable(const std::shared_ptr<AssetParameterModel> &asset, const QString &name, const QString &rawValue, const QString &label,
                                   const QStringList &extraNames = {}, const QStringList &extraNew = {})
{
    // Works for visible rows and for derived/hidden params (e.g. shader_param.color_r)
    QStringList names{name};
    QStringList values{scriptKeyedValue(asset, name, rawValue)};
    names += extraNames;
    values += extraNew;
    bool keyed = false;
    for (const QString &n : std::as_const(names)) {
        keyed = keyed || scriptKeyModel(asset, n) != nullptr;
    }
    QStringList touched = names;
    if (keyed) {
        const QStringList animated = scriptAnimatedNames(asset);
        for (const QString &n : animated) {
            if (!touched.contains(n)) touched << n;
        }
    }
    QStringList before;
    for (const QString &n : std::as_const(touched)) {
        before << asset->getParam(n);
    }
    auto apply = [asset, touched](const QStringList &vals) {
        for (int i = 0; i < touched.size(); ++i) {
            asset->setParameter(touched.at(i), vals.at(i), true);
            scriptResyncKeyframes(asset, touched.at(i));
        }
        return true;
    };
    QStringList written = before;
    for (int i = 0; i < names.size(); ++i) {
        written[i] = values.at(i);
    }
    apply(written);
    if (keyed) {
        // Without undo entries: the values before and after carry the changes. The other parameters first lose the
        // keys that only repeat their value (added earlier to match the positions of the animation now replaced)
        Fun noUndo = []() { return true; };
        Fun noRedo = []() { return true; };
        if (auto list = asset->getKeyframeModel()) {
            QList<int> writtenRows;
            for (const QString &n : std::as_const(names)) {
                if (scriptKeyModel(asset, n)) writtenRows << asset->getParamIndexFromName(n).row();
            }
            list->dropRepeatedKeyframes(writtenRows, noUndo, noRedo);
            list->alignKeyframes(noUndo, noRedo);
        }
    }
    QStringList after;
    for (const QString &n : std::as_const(touched)) {
        after << asset->getParam(n);
    }
    if (after == before) {
        return true;
    }
    apply(after); // the cached values of the aligned parameters follow MLT's
    Fun undo = [apply, before]() { return apply(before); };
    Fun redo = [apply, after]() { return apply(after); };
    pCore->pushUndo(undo, redo, label);
    return true;
}
#include "lib/localeHandling.h"
#include "mltconnection.h"
#include "mltcontroller/clipcontroller.h"
#include "monitor/monitor.h"
#include "monitor/monitormanager.h"
#include "monitor/monitorproxy.h"
#include "monitor/scopes/audiographspectrum.h"
#include "onlineresources/resourcewidget.hpp"
#include "profiles/profilemodel.hpp"
#include "profiles/profilerepository.hpp"
#include "project/cliptranscode.h"
#include "project/dialogs/archivewidget.h"
#include "project/dialogs/guideslist.h"
#include "project/dialogs/projectsettings.h"
#include "project/dialogs/temporarydata.h"
#include "project/projectmanager.h"
#include "scopes/scopemanager.h"
#include "timeline2/model/timelinefunctions.hpp"
#include "timeline2/model/timelineitemmodel.hpp"
#include "timeline2/view/timelinecontroller.h"
#include "timeline2/view/timelinetabs.hpp"
#include "timeline2/view/timelinewidget.h"
#include "titler/titlewidget.h"
#include "transitions/transitionlist/view/transitionlistwidget.hpp"
#include "transitions/transitionsrepository.hpp"
#include "widgets/progressbutton.h"
#include <config-kdenlive.h>
#ifdef USE_JOGSHUTTLE
#include "jogshuttle/jogmanager.h"
#endif
#include <KAboutData>
#include <KActionCollection>
#include <KActionMenu>
#include <KColorScheme>
#include <KConfigDialog>
#include <KConfigGroup>
#include <KCoreAddons>
#include <KDualAction>
#include <KEditToolBar>
#include <KIconEffect>
#include <KIconTheme>
#include <KLocalizedString>
#include <KMessageBox>
#include <KNSWidgets/Dialog>
#include <KNotifyConfigWidget>
#include <KRecentDirs>
#include <KShortcutsDialog>
#include <KStandardAction>
#include <KStyleManager>
#include <KToggleFullScreenAction>
#include <KToolBar>
#include <KXMLGUIFactory>
#include <QAction>
#include <QClipboard>
#include <QCollator>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyleFactory>
#include <QUndoGroup>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include <kddockwidgets/core/FloatingWindow.h>
#include <kddockwidgets/kddockwidgets_version.h>
#include <kwidgetsaddons_version.h>
#include <kxmlgui_version.h>
#if (KDDOCKWIDGETS_VERSION > KDDOCKWIDGETS_VERSION_CHECK(2, 3, 0))
#endif
#ifndef NODBUS
#endif
#ifdef USE_JOGSHUTTLE
#endif

static inline std::shared_ptr<KeyframeModelList> getEffectKeyframeModelAt(const std::shared_ptr<EffectStackModel> &stack, int effectIndex)
{
    if (!stack || effectIndex < 0 || effectIndex >= stack->rowCount()) return nullptr;
    auto effect = std::static_pointer_cast<EffectItemModel>(stack->getEffectStackRow(effectIndex));
    if (!effect) return nullptr;
    return effect->getKeyframeModel();
}

// The scripting name of an MLT keyframe type: the MLT name without "mlt_keyframe_", except smooth_natural, which
// is "smooth" (Kdenlive's "Smooth"); mlt_keyframe_smooth is "smooth_loose" (Kdenlive's "Smooth (deprecated)").
static inline QString keyframeTypeName(int type)
{
    static const char *const names[] = {"discrete",         "linear",          "smooth_loose",       "smooth",       "smooth_tight",
                                        "sinusoidal_in",    "sinusoidal_out",  "sinusoidal_in_out",  "quadratic_in", "quadratic_out",
                                        "quadratic_in_out", "cubic_in",        "cubic_out",          "cubic_in_out", "quartic_in",
                                        "quartic_out",      "quartic_in_out",  "quintic_in",         "quintic_out",  "quintic_in_out",
                                        "exponential_in",   "exponential_out", "exponential_in_out", "circular_in",  "circular_out",
                                        "circular_in_out",  "back_in",         "back_out",           "back_in_out",  "elastic_in",
                                        "elastic_out",      "elastic_in_out",  "bounce_in",          "bounce_out",   "bounce_in_out"};
    static_assert(sizeof(names) / sizeof(names[0]) == mlt_keyframe_bounce_in_out + 1, "one name per MLT keyframe type");
    if (type < 0 || type > mlt_keyframe_bounce_in_out) return QStringLiteral("linear");
    return QString::fromLatin1(names[type]);
}

static inline std::pair<std::shared_ptr<KeyframeModelList>, KeyframeModel *> getEffectKeyframeByParam(const std::shared_ptr<EffectStackModel> &stack,
                                                                                                      const QString &effectId, const QString &paramName)
{
    if (!stack) return {nullptr, nullptr};
    int row = stack->effectRow(effectId);
    if (row < 0) return {nullptr, nullptr};
    auto effect = std::static_pointer_cast<EffectItemModel>(stack->getEffectStackRow(row));
    if (!effect) return {nullptr, nullptr};
    auto listModel = effect->getKeyframeModel();
    if (!listModel) return {nullptr, nullptr};
    if (paramName.isEmpty()) {
        return {listModel, listModel->getKeyModel()};
    }
    QModelIndex paramIndex = effect->getParamIndexFromName(paramName);
    if (!paramIndex.isValid()) return {nullptr, nullptr};
    KeyframeModel *kfModel = listModel->getKeyModel(QPersistentModelIndex(paramIndex));
    if (!kfModel) return {nullptr, nullptr};
    return {listModel, kfModel};
}

static inline QVariantMap subtitleStyleToMap(const QString &name, const SubtitleStyle &s)
{
    QVariantMap m;
    m[QStringLiteral("name")] = name;
    m[QStringLiteral("fontName")] = s.fontName();
    m[QStringLiteral("fontSize")] = s.fontSize();
    m[QStringLiteral("primaryColour")] = s.primaryColour().name(QColor::HexArgb);
    m[QStringLiteral("secondaryColour")] = s.secondaryColour().name(QColor::HexArgb);
    m[QStringLiteral("outlineColour")] = s.outlineColour().name(QColor::HexArgb);
    m[QStringLiteral("backColour")] = s.backColour().name(QColor::HexArgb);
    m[QStringLiteral("bold")] = s.bold();
    m[QStringLiteral("italic")] = s.italic();
    m[QStringLiteral("underline")] = s.underline();
    m[QStringLiteral("strikeOut")] = s.strikeOut();
    m[QStringLiteral("scaleX")] = s.scaleX();
    m[QStringLiteral("scaleY")] = s.scaleY();
    m[QStringLiteral("spacing")] = s.spacing();
    m[QStringLiteral("angle")] = s.angle();
    m[QStringLiteral("borderStyle")] = s.borderStyle();
    m[QStringLiteral("outline")] = s.outline();
    m[QStringLiteral("shadow")] = s.shadow();
    m[QStringLiteral("alignment")] = s.alignment();
    m[QStringLiteral("marginL")] = s.marginL();
    m[QStringLiteral("marginR")] = s.marginR();
    m[QStringLiteral("marginV")] = s.marginV();
    return m;
}

static inline void applyStyleOverrides(SubtitleStyle &style, const QStringList &keys, const QStringList &values)
{
    int count = qMin(keys.size(), values.size());
    for (int i = 0; i < count; ++i) {
        const QString &k = keys.at(i);
        const QString &v = values.at(i);
        if (k == QLatin1String("fontName"))
            style.setFontName(v);
        else if (k == QLatin1String("fontSize"))
            style.setFontSize(v.toDouble());
        else if (k == QLatin1String("primaryColour"))
            style.setPrimaryColour(QColor(v));
        else if (k == QLatin1String("secondaryColour"))
            style.setSecondaryColour(QColor(v));
        else if (k == QLatin1String("outlineColour"))
            style.setOutlineColour(QColor(v));
        else if (k == QLatin1String("backColour"))
            style.setBackColour(QColor(v));
        else if (k == QLatin1String("bold"))
            style.setBold(v == QLatin1String("true") || v == QLatin1String("1"));
        else if (k == QLatin1String("italic"))
            style.setItalic(v == QLatin1String("true") || v == QLatin1String("1"));
        else if (k == QLatin1String("underline"))
            style.setUnderline(v == QLatin1String("true") || v == QLatin1String("1"));
        else if (k == QLatin1String("strikeOut"))
            style.setStrikeOut(v == QLatin1String("true") || v == QLatin1String("1"));
        else if (k == QLatin1String("scaleX"))
            style.setScaleX(v.toDouble());
        else if (k == QLatin1String("scaleY"))
            style.setScaleY(v.toDouble());
        else if (k == QLatin1String("spacing"))
            style.setSpacing(v.toDouble());
        else if (k == QLatin1String("angle"))
            style.setAngle(v.toDouble());
        else if (k == QLatin1String("borderStyle"))
            style.setBorderStyle(v.toInt());
        else if (k == QLatin1String("outline"))
            style.setOutline(v.toDouble());
        else if (k == QLatin1String("shadow"))
            style.setShadow(v.toDouble());
        else if (k == QLatin1String("alignment"))
            style.setAlignment(v.toInt());
        else if (k == QLatin1String("marginL"))
            style.setMarginL(v.toInt());
        else if (k == QLatin1String("marginR"))
            style.setMarginR(v.toInt());
        else if (k == QLatin1String("marginV"))
            style.setMarginV(v.toInt());
    }
}

/** @brief Change bin clip producer properties and reload it, undoable (old values are restored by undo). */
inline void scriptSetBinPropsUndoable(const QString &binId, const QStringList &names, const QStringList &values, const QString &label)
{
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return;
    QStringList old;
    for (const QString &n : names)
        old << clip->getProducerProperty(n);
    auto apply = [binId, names](const QStringList &vals) {
        auto c = pCore->projectItemModel()->getClipByBinID(binId);
        if (!c) return false;
        for (int i = 0; i < names.size(); ++i)
            c->setProducerProperty(names.at(i), vals.at(i));
        c->reloadProducer(false, false, false);
        return true;
    };
    Fun undo = [apply, old]() { return apply(old); };
    Fun redo = [apply, values]() { return apply(values); };
    redo();
    pCore->pushUndo(undo, redo, label);
}

/** @brief Several undo entries made by one script call become one step (RAII). */
class ScriptMacro
{
public:
    ScriptMacro(MainWindow *win, const QString &label)
    {
        if (win && win->m_commandStack && win->m_commandStack->activeStack()) {
            m_stack = win->m_commandStack->activeStack();
            m_topBefore = m_stack->index() > 0 ? m_stack->command(m_stack->index() - 1) : nullptr;
            m_stack->beginMacro(label);
        }
    }
    ~ScriptMacro()
    {
        if (!m_stack) return;
        m_stack->endMacro();
        // A call that changed nothing (failed, or no-op) must not leave an empty undo step. When an outer group is
        // still open the newest top level command is unchanged and nothing is done here.
        auto *top = m_stack->index() > 0 ? const_cast<QUndoCommand *>(m_stack->command(m_stack->index() - 1)) : nullptr;
        if (top && top != m_topBefore && top->childCount() == 0) {
            top->setObsolete(true); // undo of an obsolete command removes it from the stack
            m_stack->undo();
        }
    }

private:
    QUndoStack *m_stack{nullptr};
    const QUndoCommand *m_topBefore{nullptr};
};
