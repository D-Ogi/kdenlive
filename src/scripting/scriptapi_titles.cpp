// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scriptapi.h"
#include "scriptapi_helpers.h"
#include <QFile>

QString ScriptApi::scriptCreateTitleClip(const QString &titleXml, int durationFrames, const QString &clipName, const QString &parentFolderId)
{
    if (!pCore->currentDoc()) return QStringLiteral("-1");
    auto model = pCore->projectItemModel();
    QString folder = parentFolderId;
    if (folder == QStringLiteral("-1")) folder = model->getRootFolder()->clipId();

    // Decode base64-encoded XML (sent by dbus_client.py to survive dbus-send on Windows)
    QString xml = titleXml;
    if (xml.startsWith(QStringLiteral("base64:"))) {
        QByteArray decoded = QByteArray::fromBase64(xml.mid(7).toUtf8());
        xml = QString::fromUtf8(decoded);
    }

    std::unordered_map<QString, QString> properties;
    properties[QStringLiteral("xmldata")] = xml;

    return ClipCreator::createTitleClip(properties, durationFrames, clipName.isEmpty() ? i18n("Title clip") : clipName, folder, model);
}

QString ScriptApi::scriptGetTitleXml(const QString &binId)
{
    if (!pCore->currentDoc()) return QString();
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return QString();
    QString xml = clip->getProducerProperty(QStringLiteral("xmldata"));
    if (xml.isEmpty() && clip->getProducerProperty(QStringLiteral("mlt_service")) == QLatin1String("kdenlivetitle")) {
        // A title imported from a .kdenlivetitle file has no xmldata: the producer draws the file it names
        QFile file(clip->getProducerProperty(QStringLiteral("resource")));
        if (file.open(QIODevice::ReadOnly)) {
            xml = QString::fromUtf8(file.readAll());
        }
    }
    return xml;
}

bool ScriptApi::scriptSetTitleXml(const QString &binId, const QString &newXml)
{
    if (!pCore->currentDoc()) return false;
    auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    if (!clip) return false;

    // Decode base64-encoded XML if needed
    QString xml = newXml;
    if (xml.startsWith(QStringLiteral("base64:"))) {
        QByteArray decoded = QByteArray::fromBase64(xml.mid(7).toUtf8());
        xml = QString::fromUtf8(decoded);
    }

    scriptSetBinPropsUndoable(binId, {QStringLiteral("xmldata")}, {xml}, i18n("Edit title"));
    return true;
}
