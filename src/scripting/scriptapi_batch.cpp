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

QString scriptBatchText(const QJsonValue &v); // below

/** Convert one JSON value to the slot parameter type. Empty error = success.
 *  Text is accepted where qdbus accepted it (old clients pass ids as "5", numbers as "0.5", flags as "true");
 *  a value that cannot be converted is an error. */
QVariant scriptBatchArg(const QJsonValue &v, QMetaType type, QString &error)
{
    const QString text = v.isString() ? v.toString().trimmed() : QString();
    switch (type.id()) {
    case QMetaType::Int: {
        bool ok = v.isDouble();
        double d = v.toDouble();
        if (v.isString()) d = text.toDouble(&ok);
        if (!ok || std::trunc(d) != d || d < INT_MIN || d > INT_MAX) {
            error = QStringLiteral("expected an integer, got %1").arg(scriptBatchText(v));
            return {};
        }
        return QVariant(int(d));
    }
    case QMetaType::Double: {
        bool ok = v.isDouble();
        double d = v.toDouble();
        if (v.isString()) d = text.toDouble(&ok);
        if (!ok || !std::isfinite(d)) {
            error = QStringLiteral("expected a number, got %1").arg(scriptBatchText(v));
            return {};
        }
        return QVariant(d);
    }
    case QMetaType::Bool:
        if (v.isBool()) return QVariant(v.toBool());
        if (v.isDouble() && (v.toDouble() == 0 || v.toDouble() == 1)) return QVariant(v.toDouble() == 1);
        if (text == QLatin1String("true") || text == QLatin1String("1")) return QVariant(true);
        if (text == QLatin1String("false") || text == QLatin1String("0")) return QVariant(false);
        error = QStringLiteral("expected true or false, got %1").arg(scriptBatchText(v));
        return {};
    case QMetaType::QString:
        if (v.isString()) return QVariant(v.toString());
        if (v.isDouble()) return QVariant(QString::number(v.toDouble(), 'g', 15));
        if (v.isBool()) return QVariant(v.toBool() ? QStringLiteral("true") : QStringLiteral("false"));
        error = QStringLiteral("expected a string, got %1").arg(scriptBatchText(v));
        return {};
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

namespace {

/** A JSON value as compact text, for error messages. */
QString scriptBatchText(const QJsonValue &v)
{
    const QByteArray a = QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(a.mid(1, a.size() - 2));
}

/** True when the argument is (or holds) {"$ref": i}: its value then may change between int and string. */
bool scriptBatchHasRef(const QJsonValue &v)
{
    if (v.isObject()) return v.toObject().contains(QStringLiteral("$ref"));
    if (v.isArray()) {
        for (const QJsonValue &item : v.toArray())
            if (scriptBatchHasRef(item)) return true;
    }
    return false;
}

/** Replace {"$ref": i, "index": k} / {"$ref": i, "key": "..."} (also inside arrays) by the value of earlier call i. */
QJsonValue scriptBatchResolve(const QJsonValue &v, const QJsonArray &results, int current, QString &error)
{
    if (v.isArray()) {
        QJsonArray out;
        for (const QJsonValue &item : v.toArray()) {
            out.append(scriptBatchResolve(item, results, current, error));
            if (!error.isEmpty()) return {};
        }
        return out;
    }
    if (!v.isObject() || !v.toObject().contains(QStringLiteral("$ref"))) return v;
    const QJsonObject o = v.toObject();
    const QJsonValue r = o.value(QStringLiteral("$ref"));
    const double d = r.toDouble(-1);
    if (!r.isDouble() || std::trunc(d) != d || d < 0 || d >= current || int(d) >= results.size()) {
        error = QStringLiteral("$ref %1 does not name an earlier call").arg(scriptBatchText(r));
        return {};
    }
    const int i = int(d);
    const QJsonObject res = results.at(i).toObject();
    if (!res.value(QStringLiteral("ok")).toBool()) {
        error = QStringLiteral("$ref %1: call %1 (%2) failed: %3")
                    .arg(i)
                    .arg(res.value(QStringLiteral("method")).toString(), res.value(QStringLiteral("error")).toString());
        return {};
    }
    QJsonValue value = res.value(QStringLiteral("value"));
    if (o.contains(QStringLiteral("index"))) {
        const QJsonArray arr = value.toArray();
        int k = o.value(QStringLiteral("index")).toInt(INT_MIN);
        if (k < 0 && k != INT_MIN) k += arr.size(); // -1 = last
        if (!value.isArray() || k < 0 || k >= arr.size()) {
            error = QStringLiteral("$ref %1: index %2 is not in the result %3")
                        .arg(i)
                        .arg(scriptBatchText(o.value(QStringLiteral("index"))), scriptBatchText(value));
            return {};
        }
        value = arr.at(k);
    }
    if (o.contains(QStringLiteral("key"))) {
        const QString key = o.value(QStringLiteral("key")).toString();
        if (!value.isObject() || !value.toObject().contains(key)) {
            error = QStringLiteral("$ref %1: no key \"%2\" in the result %3").arg(i).arg(key, scriptBatchText(value));
            return {};
        }
        value = value.toObject().value(key);
    }
    return value;
}

/** Equality that accepts "25" == 25, "true" == true; an object "want" matches when its keys match (subset). */
bool scriptBatchMatches(const QJsonValue &got, const QJsonValue &want)
{
    if (got == want) return true;
    if (want.isObject() && got.isObject()) {
        const QJsonObject w = want.toObject(), g = got.toObject();
        for (auto it = w.constBegin(); it != w.constEnd(); ++it) {
            if (!g.contains(it.key()) || !scriptBatchMatches(g.value(it.key()), it.value())) return false;
        }
        return true;
    }
    if (want.isArray() && got.isArray()) {
        const QJsonArray w = want.toArray(), g = got.toArray();
        if (w.size() != g.size()) return false;
        for (int i = 0; i < w.size(); ++i)
            if (!scriptBatchMatches(g.at(i), w.at(i))) return false;
        return true;
    }
    auto asText = [](const QJsonValue &x) -> QString {
        if (x.isString()) return x.toString();
        if (x.isBool()) return x.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        if (x.isDouble()) return QString::number(x.toDouble(), 'g', 15);
        return QStringLiteral("\x01"); // null, object, array: no loose match
    };
    if (got.isDouble() || want.isDouble()) {
        bool a = false, b = false;
        const double x = asText(got).toDouble(&a), y = asText(want).toDouble(&b);
        return a && b && x == y;
    }
    return asText(got) == asText(want) && asText(got) != QStringLiteral("\x01");
}

/** Check a call's "expect": {"key"|"index" to pick a part, "equals": v, "not": [v, ...]}. Empty = passed. */
QString scriptBatchExpect(const QJsonObject &e, QJsonValue value)
{
    if (e.contains(QStringLiteral("index"))) value = value.toArray().at(e.value(QStringLiteral("index")).toInt());
    if (e.contains(QStringLiteral("key"))) value = value.toObject().value(e.value(QStringLiteral("key")).toString());
    if (e.contains(QStringLiteral("not"))) {
        for (const QJsonValue &bad : e.value(QStringLiteral("not")).toArray()) {
            if (scriptBatchMatches(value, bad)) return QStringLiteral("expect failed: got %1").arg(scriptBatchText(value));
        }
    }
    if (e.contains(QStringLiteral("equals")) && !scriptBatchMatches(value, e.value(QStringLiteral("equals")))) {
        return QStringLiteral("expect failed: wanted %1, got %2").arg(scriptBatchText(e.value(QStringLiteral("equals"))), scriptBatchText(value));
    }
    return {};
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
                const bool fromRef = scriptBatchHasRef(args.at(a));
                QJsonValue arg = scriptBatchResolve(args.at(a), results, n, why);
                if (!why.isEmpty()) {
                    bad = a;
                    break;
                }
                // A result reused as an argument may be an id as text ("5") where an int is wanted, or the other way
                const QMetaType type = method.parameterMetaType(a);
                if (fromRef && type.id() == QMetaType::Int && arg.isString()) {
                    bool ok = false;
                    const int x = arg.toString().toInt(&ok);
                    if (ok) arg = x;
                } else if (fromRef && type.id() == QMetaType::QString && arg.isDouble()) {
                    arg = QString::number(arg.toDouble(), 'g', 15);
                }
                values << scriptBatchArg(arg, type, why);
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
                    // "expect": the caller's check of the result; a failed check is a failed call (stops and rolls back)
                    if (call.contains(QStringLiteral("expect"))) {
                        const QString failed = scriptBatchExpect(call.value(QStringLiteral("expect")).toObject(), res.value(QStringLiteral("value")));
                        if (!failed.isEmpty()) callError(failed);
                    }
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
