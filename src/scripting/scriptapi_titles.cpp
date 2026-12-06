// SPDX-FileCopyrightText: 2026 Kdenlive fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scriptapi.h"
#include "scriptapi_helpers.h"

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
    return clip->getProducerProperty(QStringLiteral("xmldata"));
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

    clip->setProducerProperty(QStringLiteral("xmldata"), xml);
    clip->reloadProducer(false, false, false);
    return true;
}
