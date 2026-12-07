/*
    SPDX-FileCopyrightText: 2026 Kdenlive contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

// scriptBatch: many scripting calls in one D-Bus call, JSON in and JSON out.
// Why: the text output of dbus-send/qdbus cannot carry a value with a newline (subtitles, notes, title XML),
// gives no types, and costs one process start per call.

#include "mainwindow.h"
#include "scriptapi.h"
#include "scriptapi_helpers.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaMethod>
#include <QUndoCommand>
#include <QUndoGroup>
#include <QUndoStack>

#include <cmath>
#include <exception>

namespace {

/** Compact JSON with every non-ASCII character as \\uXXXX (valid JSON, safe for any console code page). */
QString scriptBatchJson(const QJsonObject &o)
{
    const QString text = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        if (c.unicode() < 128) {
            out += c;
        } else {
            out += QStringLiteral("\\u%1").arg(uint(c.unicode()), 4, 16, QLatin1Char('0'));
        }
    }
    return out;
}

/** Methods that must not run inside an undo group: they replace the project or undo/redo.
 *  scriptBeginUndoGroup/scriptEndUndoGroup are allowed (a client opens and closes its own group in separate calls);
 *  only closing the batch's own group from inside the batch is refused. */
bool scriptBatchDeniedInGroup(const QByteArray &name)
{
    static const QList<QByteArray> denied{"scriptNewProject", "scriptOpenProject", "scriptSetActiveSequence", "scriptCreateSequence", "scriptSetProjectProfile",
                                          "scriptUndo",       "scriptRedo"};
    return denied.contains(name);
}

/** Convert one JSON value to the slot parameter type. Empty error = success. */
QVariant scriptBatchArg(const QJsonValue &v, QMetaType type, QString &error)
{
    switch (type.id()) {
    case QMetaType::Int: {
        if (!v.isDouble()) {
            error = QStringLiteral("expected an integer");
            return {};
        }
        const double d = v.toDouble();
        if (std::trunc(d) != d || d < INT_MIN || d > INT_MAX) {
            error = QStringLiteral("expected an integer, got %1").arg(d);
            return {};
        }
        return QVariant(int(d));
    }
    case QMetaType::Double:
        if (!v.isDouble()) {
            error = QStringLiteral("expected a number");
            return {};
        }
        return QVariant(v.toDouble());
    case QMetaType::Bool:
        if (!v.isBool()) {
            error = QStringLiteral("expected true or false");
            return {};
        }
        return QVariant(v.toBool());
    case QMetaType::QString:
        if (!v.isString()) {
            error = QStringLiteral("expected a string");
            return {};
        }
        return QVariant(v.toString());
    case QMetaType::QStringList: {
        if (!v.isArray()) {
            error = QStringLiteral("expected an array of strings");
            return {};
        }
        QStringList list;
        for (const QJsonValue &item : v.toArray()) {
            if (item.isString()) {
                list << item.toString();
            } else if (item.isDouble()) {
                list << QString::number(item.toDouble(), 'g', 17);
            } else {
                error = QStringLiteral("expected an array of strings");
                return {};
            }
        }
        return QVariant(list);
    }
    default:
        if (type == QMetaType::fromType<QList<int>>()) {
            if (!v.isArray()) {
                error = QStringLiteral("expected an array of integers");
                return {};
            }
            QList<int> list;
            for (const QJsonValue &item : v.toArray()) {
                const double d = item.toDouble(std::nan(""));
                if (!item.isDouble() || std::trunc(d) != d) {
                    error = QStringLiteral("expected an array of integers");
                    return {};
                }
                list << int(d);
            }
            return QVariant::fromValue(list);
        }
        error = QStringLiteral("parameter type %1 is not supported in a batch").arg(QString::fromLatin1(type.name()));
        return {};
    }
}

} // namespace

QString ScriptApi::scriptBatch(const QString &request)
{
    QJsonObject out;
    QJsonArray results;
    auto fail = [&out](const QString &why) {
        out[QStringLiteral("ok")] = false;
        out[QStringLiteral("error")] = why;
        return scriptBatchJson(out);
    };

    // "@<path>": the request is in a UTF-8 file (a command line on Windows holds about 32 000 characters)
    QByteArray raw = request.toUtf8();
    if (request.startsWith(QLatin1Char('@'))) {
        QFile f(request.mid(1));
        if (!f.open(QIODevice::ReadOnly)) return fail(QStringLiteral("cannot read %1").arg(request.mid(1)));
        raw = f.readAll();
    }
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &perr);
    if (perr.error != QJsonParseError::NoError) return fail(QStringLiteral("JSON: %1 at %2").arg(perr.errorString()).arg(perr.offset));

    QJsonArray calls;
    QString label;
    bool stopOnError = true;
    if (doc.isArray()) {
        calls = doc.array();
    } else if (doc.isObject()) {
        const QJsonObject o = doc.object();
        calls = o.value(QStringLiteral("calls")).toArray();
        label = o.value(QStringLiteral("label")).toString();
        stopOnError = o.value(QStringLiteral("stop_on_error")).toBool(true);
    } else {
        return fail(QStringLiteral("expected an array of calls or an object with \"calls\""));
    }

    QUndoStack *stack = (m_win->m_commandStack ? m_win->m_commandStack->activeStack() : nullptr);
    const bool grouped = !label.isEmpty() && stack;
    const QUndoCommand *topBefore = (stack && stack->index() > 0) ? stack->command(stack->index() - 1) : nullptr;
    if (grouped) scriptBeginUndoGroup(label);
    const bool inGroup = m_undoGroupDepth > 0;
    const int ownDepth = m_undoGroupDepth; // depth of the batch's own group (or of the caller's group)

    const QMetaObject *mo = metaObject();
    bool allOk = true;
    for (int n = 0; n < calls.size(); ++n) {
        const QJsonObject call = calls.at(n).toObject();
        const QByteArray name = call.value(QStringLiteral("method")).toString().toLatin1();
        const QJsonArray args = call.value(QStringLiteral("args")).toArray();
        QJsonObject res;
        res[QStringLiteral("method")] = QString::fromLatin1(name);
        auto callError = [&](const QString &why, int argIndex = -1) {
            res[QStringLiteral("ok")] = false;
            res[QStringLiteral("error")] = why;
            if (argIndex >= 0) res[QStringLiteral("arg")] = argIndex;
        };

        // find the slot: Q_SCRIPTABLE, name "script...", same argument count (default arguments make one method per count)
        QMetaMethod method;
        bool nameFound = false;
        for (int i = mo->methodOffset(); i < mo->methodCount(); ++i) {
            const QMetaMethod m = mo->method(i);
            if (m.name() != name || !(m.attributes() & QMetaMethod::Scriptable)) continue;
            nameFound = true;
            if (m.parameterCount() == args.size()) {
                method = m;
                break;
            }
        }
        if (!name.startsWith("script") || name == "scriptBatch") {
            callError(QStringLiteral("not allowed in a batch"));
        } else if (!nameFound) {
            callError(QStringLiteral("no such method"));
        } else if (!method.isValid()) {
            callError(QStringLiteral("wrong number of arguments (%1)").arg(args.size()));
        } else if (inGroup && scriptBatchDeniedInGroup(name)) {
            callError(QStringLiteral("not allowed inside an undo group"));
        } else if (grouped && name == "scriptEndUndoGroup" && m_undoGroupDepth <= ownDepth) {
            callError(QStringLiteral("would close the batch's own undo group"));
        } else {
            QList<QVariant> values;
            QString why;
            int bad = -1;
            for (int a = 0; a < args.size(); ++a) {
                values << scriptBatchArg(args.at(a), method.parameterMetaType(a), why);
                if (!why.isEmpty()) {
                    bad = a;
                    break;
                }
            }
            if (bad >= 0) {
                callError(why, bad);
            } else {
                const bool isVoid = method.returnMetaType().id() == QMetaType::Void;
                QVariant ret = isVoid ? QVariant() : QVariant(method.returnMetaType());
                void *argv[11] = {isVoid ? nullptr : ret.data()};
                for (int a = 0; a < values.size() && a < 10; ++a)
                    argv[a + 1] = values[a].data();
                try {
                    QMetaObject::metacall(this, QMetaObject::InvokeMetaMethod, method.methodIndex(), argv);
                    res[QStringLiteral("ok")] = true;
                    res[QStringLiteral("value")] = isVoid ? QJsonValue() : QJsonValue::fromVariant(ret);
                } catch (const std::exception &e) {
                    callError(QStringLiteral("exception: %1").arg(QString::fromUtf8(e.what())));
                } catch (...) {
                    callError(QStringLiteral("exception"));
                }
            }
        }
        if (!res.value(QStringLiteral("ok")).toBool()) allOk = false;
        res[QStringLiteral("index")] = n;
        results.append(res);
        if (!allOk && stopOnError) break;
    }

    bool rolledBack = false;
    if (grouped) {
        scriptEndUndoGroup();
        // the group is the newest top level command when it was opened at top level
        QUndoCommand *top = (stack->index() > 0) ? const_cast<QUndoCommand *>(stack->command(stack->index() - 1)) : nullptr;
        const bool ours = top && top != topBefore && m_undoGroupDepth == 0;
        if (ours && top->childCount() == 0) {
            top->setObsolete(true); // empty group: undo removes the entry
            stack->undo();
        } else if (ours && !allOk && stopOnError) {
            stack->undo();
            rolledBack = true;
        }
    }
    out[QStringLiteral("ok")] = allOk;
    out[QStringLiteral("results")] = results;
    out[QStringLiteral("rolled_back")] = rolledBack;
    return scriptBatchJson(out);
}
