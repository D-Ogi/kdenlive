/*
    SPDX-FileCopyrightText: 2026 Kdenlive scripting fork
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

// UI parity helpers for scripts: read the widgets of a panel and drive them the way a person does (typed text,
// clicks, menu actions), through Qt events sent to the widget. The system cursor and keyboard are never used, so
// a test does not disturb the person at the computer. UI Automation cannot see widgets inside item views (the
// effect stack keeps its parameter widgets there); these calls can.

#include "mainwindow.h"
#include "scriptapi.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFocusEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>

namespace {

QList<QWidget *> childWidgets(QWidget *w)
{
    return w->findChildren<QWidget *>(Qt::FindDirectChildrenOnly);
}

QString widgetText(QWidget *w)
{
    if (auto *spin = qobject_cast<QAbstractSpinBox *>(w)) return spin->text();
    if (auto *edit = qobject_cast<QLineEdit *>(w)) return edit->text();
    if (auto *combo = qobject_cast<QComboBox *>(w)) return combo->currentText();
    if (auto *label = qobject_cast<QLabel *>(w)) return label->text();
    if (auto *button = qobject_cast<QAbstractButton *>(w)) return button->text();
    if (auto *slider = qobject_cast<QAbstractSlider *>(w)) return QString::number(slider->value());
    return {};
}

QWidget *byPath(QWidget *root, const QString &path)
{
    QWidget *w = root;
    if (path.isEmpty()) return w;
    for (const QString &part : path.split(QLatin1Char('/'))) {
        bool ok = false;
        const int i = part.toInt(&ok);
        const QList<QWidget *> children = childWidgets(w);
        if (!ok || i < 0 || i >= children.size()) return nullptr;
        w = children.at(i);
    }
    return w;
}

void sendKey(QWidget *target, int key, const QString &text = {}, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QKeyEvent press(QEvent::KeyPress, key, mods, text);
    QCoreApplication::sendEvent(target, &press);
    QKeyEvent release(QEvent::KeyRelease, key, mods, text);
    QCoreApplication::sendEvent(target, &release);
}

QList<QAction *> allActions(QWidget *w)
{
    QList<QAction *> found = w->actions();
    if (auto *tool = qobject_cast<QToolButton *>(w); tool && tool->menu()) found << tool->menu()->actions();
    if (auto *tool = qobject_cast<QToolButton *>(w); tool && tool->defaultAction() && tool->defaultAction()->menu()) {
        found << tool->defaultAction()->menu()->actions();
    }
    for (int i = 0; i < found.size(); ++i) { // open sub-menus too
        if (QMenu *sub = found.at(i)->menu()) {
            for (QAction *a : sub->actions()) {
                if (!found.contains(a)) found << a;
            }
        }
    }
    return found;
}

QString plain(QString s)
{
    return s.remove(QLatin1Char('&')).trimmed();
}

void collect(QWidget *root, QWidget *w, const QString &path, QJsonArray &out)
{
    if (out.size() >= 3000) return;
    const QList<QWidget *> children = childWidgets(w);
    for (int i = 0; i < children.size(); ++i) {
        QWidget *c = children.at(i);
        if (!c->isVisible()) continue;
        const QString p = path.isEmpty() ? QString::number(i) : path + QLatin1Char('/') + QString::number(i);
        QJsonObject o;
        o[QStringLiteral("path")] = p;
        o[QStringLiteral("class")] = QString::fromLatin1(c->metaObject()->className());
        if (!c->objectName().isEmpty()) o[QStringLiteral("name")] = c->objectName();
        const QString text = widgetText(c);
        if (!text.isEmpty()) o[QStringLiteral("text")] = text;
        if (!c->toolTip().isEmpty()) o[QStringLiteral("tip")] = c->toolTip().left(200);
        if (auto *button = qobject_cast<QAbstractButton *>(c); button && button->isCheckable()) o[QStringLiteral("checked")] = button->isChecked();
        if (!c->isEnabled()) o[QStringLiteral("enabled")] = false;
        if (qobject_cast<QToolButton *>(c)) { // a menu button (e.g. keyframe interpolation): its checked action
            for (QAction *a : allActions(c)) {
                if (a->isCheckable() && a->isChecked()) {
                    o[QStringLiteral("current")] = plain(a->text());
                    break;
                }
            }
        }
        const QPoint tl = c->mapTo(root, QPoint(0, 0));
        o[QStringLiteral("x")] = tl.x();
        o[QStringLiteral("y")] = tl.y();
        o[QStringLiteral("w")] = c->width();
        o[QStringLiteral("h")] = c->height();
        out.append(o);
        collect(root, c, p, out);
    }
}

} // namespace

QWidget *ScriptApi::scriptUiRoot(const QString &panel) const
{
    if (panel.isEmpty() || panel == QLatin1String("main_window")) return m_win;
    const auto docks = m_win->mainDockWindow->findChildren<KDDockWidgets::QtWidgets::DockWidget *>();
    for (auto *dock : docks) {
        if (dock->objectName() == panel) return dock;
    }
    return nullptr;
}

bool ScriptApi::scriptUiShowPanel(const QString &panel)
{
    auto *dock = qobject_cast<KDDockWidgets::QtWidgets::DockWidget *>(scriptUiRoot(panel));
    if (!dock) return false;
    dock->open();
    dock->setAsCurrentTab();
    QCoreApplication::processEvents();
    return dock->isVisible();
}

QString ScriptApi::scriptUiTree(const QString &panel)
{
    QWidget *root = scriptUiRoot(panel);
    if (!root) return QStringLiteral("{\"error\":\"no panel %1\"}").arg(panel);
    QJsonArray out;
    collect(root, root, QString(), out);
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

QVariantMap ScriptApi::scriptUiType(const QString &panel, const QString &path, const QString &text, bool enter)
{
    auto fail = [](const QString &e) { return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), e}}; };
    QWidget *root = scriptUiRoot(panel);
    if (!root) return fail(QStringLiteral("no panel %1").arg(panel));
    QWidget *w = byPath(root, path);
    if (!w) return fail(QStringLiteral("no widget at %1").arg(path));
    // The path may name a composite widget (a DragValue): type into its first visible field.
    QWidget *target = (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w)) ? w : nullptr;
    if (!target) {
        for (QWidget *c : w->findChildren<QWidget *>()) {
            if (c->isVisible() && (qobject_cast<QAbstractSpinBox *>(c) || qobject_cast<QLineEdit *>(c))) {
                target = c;
                break;
            }
        }
    }
    if (!target || !target->isVisible() || !target->isEnabled()) return fail(QStringLiteral("no visible, enabled text field at %1").arg(path));
    target->setFocus(Qt::OtherFocusReason);
    if (auto *spin = qobject_cast<QAbstractSpinBox *>(target)) {
        spin->selectAll();
    } else if (auto *edit = qobject_cast<QLineEdit *>(target)) {
        edit->selectAll();
    }
    for (const QChar ch : text) {
        // Qt key codes of printable ASCII are the upper-case character codes
        const int key = ch.unicode() < 0x80 ? ch.toUpper().unicode() : 0;
        sendKey(target, key, QString(ch));
    }
    if (enter) {
        // Some fields commit on Return themselves (QAbstractSpinBox), others only clear their focus and commit on
        // the focus-out that follows (TimecodeDisplay). With Kdenlive's window inactive (the person works in
        // another program) setFocus gives no real focus, so that focus-out never comes: send it when Return
        // committed nothing. Activating the window instead would take the focus away from the person.
        bool finished = false;
        QList<QMetaObject::Connection> watch;
        auto mark = [&finished]() { finished = true; };
        if (auto *spin = qobject_cast<QAbstractSpinBox *>(target)) watch << QObject::connect(spin, &QAbstractSpinBox::editingFinished, mark);
        if (auto *edit = qobject_cast<QLineEdit *>(target)) watch << QObject::connect(edit, &QLineEdit::editingFinished, mark);
        for (auto *edit : target->findChildren<QLineEdit *>()) {
            watch << QObject::connect(edit, &QLineEdit::editingFinished, mark);
        }
        sendKey(target, Qt::Key_Return);
        if (!finished && !target->hasFocus()) {
            QFocusEvent out(QEvent::FocusOut, Qt::OtherFocusReason);
            QCoreApplication::sendEvent(target, &out);
        }
        for (const auto &c : std::as_const(watch)) {
            QObject::disconnect(c);
        }
    }
    QCoreApplication::processEvents();
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("text"), widgetText(target)},
            {QStringLiteral("class"), QString::fromLatin1(target->metaObject()->className())}};
}

QVariantMap ScriptApi::scriptUiClick(const QString &panel, const QString &path)
{
    auto fail = [](const QString &e) { return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), e}}; };
    QWidget *root = scriptUiRoot(panel);
    if (!root) return fail(QStringLiteral("no panel %1").arg(panel));
    QPointer<QWidget> w = byPath(root, path);
    if (!w || !w->isVisible()) return fail(QStringLiteral("no visible widget at %1").arg(path));
    if (!w->isEnabled()) return fail(QStringLiteral("the widget at %1 is disabled").arg(path));
    const QString cls = QString::fromLatin1(w->metaObject()->className());
    // Deferred: a click may open a modal dialog, which must not block this D-Bus reply.
    QTimer::singleShot(0, w, [w]() {
        if (!w) return;
        const QPointF local(w->width() / 2.0, w->height() / 2.0);
        const QPointF global = w->mapToGlobal(local);
        QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(w, &press);
        if (!w) return;
        QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(w, &release);
    });
    return {{QStringLiteral("ok"), true}, {QStringLiteral("class"), cls}};
}

QVariantMap ScriptApi::scriptUiTriggerAction(const QString &panel, const QString &path, const QString &actionText)
{
    auto fail = [](const QString &e) { return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), e}}; };
    QWidget *root = scriptUiRoot(panel);
    if (!root) return fail(QStringLiteral("no panel %1").arg(panel));
    QWidget *w = byPath(root, path);
    if (!w) return fail(QStringLiteral("no widget at %1").arg(path));
    const QList<QAction *> actions = allActions(w);
    QStringList names;
    for (QAction *a : actions) {
        if (a->isSeparator()) continue;
        names << plain(a->text());
        if (plain(a->text()).compare(actionText, Qt::CaseInsensitive) == 0 || a->objectName() == actionText) {
            if (!a->isEnabled()) return fail(QStringLiteral("action %1 is disabled").arg(actionText));
            QPointer<QAction> act = a;
            QTimer::singleShot(0, a, [act]() {
                if (act) act->trigger();
            });
            return {{QStringLiteral("ok"), true}, {QStringLiteral("action"), plain(a->text())}};
        }
    }
    return fail(QStringLiteral("no action %1; the widget has: %2").arg(actionText, names.join(QStringLiteral(", "))));
}
