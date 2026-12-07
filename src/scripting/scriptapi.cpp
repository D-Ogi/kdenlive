// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scriptapi.h"

#include "kdenlive_debug.h"
#include "mainwindow.h"

#ifndef NODBUS
#include <QDBusConnection>
#endif

ScriptApi::ScriptApi(MainWindow *win)
    : QObject(win)
    , m_win(win)
{
}

bool ScriptApi::registerOnBus()
{
#ifndef NODBUS
    const bool ok = QDBusConnection::sessionBus().registerObject(QStringLiteral("/MainWindow"), this,
                                                                 QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
    qCDebug(KDENLIVE_LOG) << "D-Bus: registerObject /MainWindow (ScriptApi) ->" << ok;
    return ok;
#else
    return false;
#endif
}

#ifndef NODBUS
void ScriptApi::exitApp()
{
    m_win->exitApp();
}
#endif
