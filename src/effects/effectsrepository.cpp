/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "effectsrepository.hpp"
#include "assets/assetlist/view/assetlistwidget.hpp"
#include "core.h"
#include "kdenlivesettings.h"
#include "utils/qstringutils.h"
#include "xml/xml.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTextStream>

#include <KLocalizedString>
#include <KMessageBox>

#include <mlt++/Mlt.h>

std::unique_ptr<EffectsRepository> EffectsRepository::instance;
std::once_flag EffectsRepository::m_onceFlag;

EffectsRepository::EffectsRepository()
    : AbstractAssetsRepository<AssetListType::AssetType>()
{
    init();
    loadAeJsonEffects();
    // Check that our favorite effects are valid
    QStringList invalidEffect;
    const QStringList effects = KdenliveSettings::favorite_effects();
    for (const QString &effect : effects) {
        if (!exists(effect)) {
            invalidEffect << effect;
        }
    }
    if (!invalidEffect.isEmpty()) {
        pCore->displayMessage(i18n("Some of your favorite effects are invalid and were removed: %1", invalidEffect.join(QLatin1Char(','))), ErrorMessage);
        QStringList newFavorites = KdenliveSettings::favorite_effects();
        for (const QString &effect : std::as_const(invalidEffect)) {
            newFavorites.removeAll(effect);
        }
        KdenliveSettings::setFavorite_effects(newFavorites);
    }
}

Mlt::Properties *EffectsRepository::retrieveListFromMlt() const
{
    return pCore->getMltRepository()->filters();
}

Mlt::Properties *EffectsRepository::getMetadata(const QString &effectId) const
{
    return pCore->getMltRepository()->metadata(mlt_service_filter_type, effectId.toLatin1().data());
}

void EffectsRepository::parseCustomAssetFile(const QString &file_name, std::unordered_map<QString, Info> &customAssets) const
{
    QDomDocument doc;
    if (!Xml::docContentFromFile(doc, file_name, false)) {
        return;
    }

    QDomElement base = doc.documentElement();
    if (base.tagName() == QLatin1String("effectgroup")) {
        QDomNodeList effects = base.elementsByTagName(QStringLiteral("effect"));
        if (effects.count() >= 1) {
            // Effect group
            Info result;
            result.xml = base;
            result.description = Xml::getSubTagContent(base, QStringLiteral("description"));
            // Get group type
            QString type = base.attribute(QStringLiteral("type"), QString());
            if (file_name.contains(QStringLiteral("effect-templates"))) {
                const QString localFolder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
                bool isLocalFile = false;
                if (!localFolder.isEmpty()) {
                    QDir localDir(localFolder);
                    if (!localDir.relativeFilePath(file_name).startsWith(QLatin1String(".."))) {
                        // The file is inside our local storage folder
                        isLocalFile = true;
                    }
                }
                if (type == QLatin1String("customAudio")) {
                    result.type = isLocalFile ? AssetListType::AssetType::TemplateCustomAudio : AssetListType::AssetType::TemplateAudio;
                } else {
                    result.type = isLocalFile ? AssetListType::AssetType::TemplateCustom : AssetListType::AssetType::Template;
                }
            } else {
                if (type == QLatin1String("customAudio")) {
                    result.type = AssetListType::AssetType::CustomAudio;
                } else {
                    result.type = AssetListType::AssetType::Custom;
                }
            }
            setDefaultFeatures(result);
            // TODO: handle effect group features

            for (int i = 0; i < effects.count(); ++i) {
                QDomNode currentNode = effects.item(i);
                if (currentNode.isNull()) {
                    continue;
                }
                QDomElement currentEffect = currentNode.toElement();
                QString currentId = currentEffect.attribute(QStringLiteral("id"), QString());
                if (currentId.isEmpty()) {
                    currentId = currentEffect.attribute(QStringLiteral("tag"), QString());
                }
                if (!exists(currentId) && customAssets.count(currentId) == 0) {
                    qWarning() << "unsupported effect in group" << currentId << ":" << file_name;
                    return;
                }
            }
            result.id = base.attribute(QStringLiteral("id"), QString());
            if (result.id.isEmpty()) {
                result.id = QFileInfo(file_name).baseName();
            }
            if (!result.id.isEmpty()) {
                result.name = Xml::getSubTagContent(base, QStringLiteral("name"));
                if (result.name.isEmpty()) {
                    result.name = result.id;
                }
                if (m_includedList.contains(result.mltId)) {
                    result.included = true;
                }
                QDomNode features = base.firstChildElement(QLatin1String("features"));
                if (!features.isNull()) {
                    QDomNodeList featuresList = features.childNodes();
                    for (int i = 0; i < featuresList.count(); i++) {
                        const QDomElement &e = featuresList.at(i).toElement();
                        result.features.insert(e.attribute(QLatin1String("name")), e.attribute(QLatin1String("supported")) == QLatin1String("true"));
                    }
                }
                customAssets[result.id] = result;
            }
            return;
        }
    }
    QDomNodeList effects = doc.elementsByTagName(QStringLiteral("effect"));
    int nbr_effect = effects.count();
    if (nbr_effect == 0) {
        qWarning() << "broken effect:" << file_name;
        return;
    }

    for (int i = 0; i < nbr_effect; ++i) {
        QDomNode currentNode = effects.item(i);
        if (currentNode.isNull()) {
            continue;
        }

        QDomElement currentEffect = currentNode.toElement();
        // First get asset type, Video effect by default
        AssetListType::AssetType assetType = AssetListType::AssetType::Video;
        const QString type = currentEffect.attribute(QStringLiteral("type"), QString());
        if (type == QLatin1String("audio")) {
            assetType = AssetListType::AssetType::Audio;
        } else if (type == QLatin1String("customVideo")) {
            assetType = AssetListType::AssetType::Custom;
        } else if (type == QLatin1String("customAudio")) {
            assetType = AssetListType::AssetType::CustomAudio;
        } else if (type == QLatin1String("hidden")) {
            assetType = AssetListType::AssetType::Hidden;
        } else if (type == QLatin1String("custom")) {
            // Old type effect, update to customVideo / customAudio
            const QString effectTag = currentEffect.attribute(QStringLiteral("tag"));
            std::unique_ptr<Mlt::Properties> metadata(getMetadata(effectTag));
            if (metadata && metadata->is_valid()) {
                Mlt::Properties tags(mlt_properties(metadata->get_data("tags")));
                if (QString(tags.get(0)) == QLatin1String("Audio")) {
                    assetType = AssetListType::AssetType::CustomAudio;
                    currentEffect.setAttribute(QStringLiteral("type"), QStringLiteral("customAudio"));
                } else {
                    assetType = AssetListType::AssetType::Custom;
                    currentEffect.setAttribute(QStringLiteral("type"), QStringLiteral("customVideo"));
                }
                Xml::docContentToFile(doc, file_name);
            }
        } else if (type == QLatin1String("text")) {
            assetType = AssetListType::AssetType::Text;
        }
        Info result;
        bool ok = parseInfoFromXml(currentEffect, result);
        if (!ok) {
            continue;
        }
        if (result.type != AssetListType::AssetType::Hidden) {
            result.type = assetType;
        }

        if (customAssets.count(result.id) > 0) {
            if (result.version < customAssets.at(result.id).version) {
                continue;
            }
        }
        customAssets[result.id] = result;
    }
}

std::unique_ptr<EffectsRepository> &EffectsRepository::get()
{
    std::call_once(m_onceFlag, [] { instance.reset(new EffectsRepository()); });
    return instance;
}

QStringList EffectsRepository::assetDirs() const
{
    QStringList dirs = QStandardPaths::locateAll(QStandardPaths::AppDataLocation, QStringLiteral("effect-templates"), QStandardPaths::LocateDirectory);
#ifdef Q_OS_WIN
    // On Windows, KNS downloads effects in AppData/local
    dirs << QStandardPaths::locateAll(QStandardPaths::AppLocalDataLocation, QStringLiteral("effect-templates"), QStandardPaths::LocateDirectory);
#endif
    dirs.append(QStandardPaths::locateAll(QStandardPaths::AppDataLocation, QStringLiteral("effects"), QStandardPaths::LocateDirectory));

    dirs << qtDataDir(QStringLiteral("effect-templates"));
    dirs << qtDataDir(QStringLiteral("effects"));

    return dirs;
}

void EffectsRepository::parseType(Mlt::Properties *metadata, Info &res)
{
    res.type = AssetListType::AssetType::Video;
    Mlt::Properties tags(mlt_properties(metadata->get_data("tags")));
    if (QString(tags.get(0)) == QLatin1String("Audio")) {
        res.type = AssetListType::AssetType::Audio;
    }
}

QStringList EffectsRepository::assetIncludedPath() const
{
    QStringList results = {QStringLiteral(":data/included_effects.txt")};
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/effects/"));
    if (dir.exists() && dir.exists(QStringLiteral("included_effects.txt"))) {
        results << dir.absoluteFilePath(QStringLiteral("included_effects.txt"));
    }
    return results;
}

QStringList EffectsRepository::assetExcludedPath() const
{
    return {QStringLiteral(":data/excluded_effects.txt")};
}

QStringList EffectsRepository::assetHiddenPath() const
{
    return {QStringLiteral(":data/hidden_effects.txt")};
}

QString EffectsRepository::assetPreferredListPath() const
{
    return QStringLiteral(":data/preferred_effects.txt");
}
std::unique_ptr<Mlt::Filter> EffectsRepository::getEffect(const QString &effectId) const
{
    Q_ASSERT(exists(effectId));
    QString service_name = m_assets.at(effectId).mltId;
    // We create the Mlt element from its name
    auto filter = std::make_unique<Mlt::Filter>(pCore->getProjectProfile(), service_name.toLatin1().constData(), nullptr);
    return filter;
}

bool EffectsRepository::hasInternalEffect(const QString &effectId) const
{
    // Retrieve the list of MLT's available assets.
    QScopedPointer<Mlt::Properties> assets(retrieveListFromMlt());
    int max = assets->count();
    for (int i = 0; i < max; ++i) {
        if (assets->get_name(i) == effectId) {
            return true;
        }
    }
    return false;
}

QString EffectsRepository::getCustomPath(const QString &id)
{
    QString customAssetDir = QStandardPaths::locate(QStandardPaths::AppDataLocation, QStringLiteral("effects"), QStandardPaths::LocateDirectory);
    QDir current_dir(customAssetDir);
    return current_dir.absoluteFilePath(QStringLiteral("%1.xml").arg(id));
}

QPair<QString, QString> EffectsRepository::reloadCustom(const QString &path)
{
    std::unordered_map<QString, Info> customAssets;
    parseCustomAssetFile(path, customAssets);
    QPair<QString, QString> result;
    // TODO: handle files with several effects
    for (const auto &custom : customAssets) {
        // Custom assets should override default ones
        m_assets[custom.first] = custom.second;
        result.first = custom.first;
        result.second = custom.second.mltId;
    }
    return result;
}

bool EffectsRepository::isGroup(const QString &assetId) const
{
    if (m_assets.count(assetId) > 0) {
        QDomElement xml = m_assets.at(assetId).xml;
        if (xml.tagName() == QLatin1String("effectgroup")) {
            return true;
        }
    }
    return false;
}

QPair<QStringList, QStringList> EffectsRepository::fixDeprecatedEffects()
{
    QString customAssetDir = QStandardPaths::locate(QStandardPaths::AppDataLocation, QStringLiteral("effects"), QStandardPaths::LocateDirectory);
    QPair<QStringList, QStringList> results;
    QDir current_dir(customAssetDir);
    QStringList filter;
    filter << QStringLiteral("*.xml");
    const QStringList fileList = current_dir.entryList(filter, QDir::Files);
    for (const auto &file : fileList) {
        QString path = current_dir.absoluteFilePath(file);
        QPair<QString, QString> fixResult = fixCustomAssetFile(path);
        if (!fixResult.first.isEmpty()) {
            results.first << fixResult.first;
        } else if (!fixResult.second.isEmpty()) {
            results.second << fixResult.second;
        }
    }
    return results;
}

QPair<QString, QString> EffectsRepository::fixCustomAssetFile(const QString &path)
{
    QPair<QString, QString> results;
    QDomDocument doc;
    if (!Xml::docContentFromFile(doc, path, false)) {
        return results;
    }

    QDomElement base = doc.documentElement();
    if (base.tagName() == QLatin1String("effectgroup")) {
        // Groups not implemented
        return results;
    }
    QDomNodeList effects = doc.elementsByTagName(QStringLiteral("effect"));

    int nbr_effect = effects.count();
    if (nbr_effect == 0) {
        qWarning() << "broken effect:" << path;
        results.second = path;
        return results;
    }
    bool effectAdjusted = false;
    for (int i = 0; i < nbr_effect; ++i) {
        QDomNode currentNode = effects.item(i);
        if (currentNode.isNull()) {
            continue;
        }
        QDomElement currentEffect = currentNode.toElement();
        Info result;
        bool ok = parseInfoFromXml(currentEffect, result);
        if (!ok) {
            continue;
        }
        if (currentEffect.hasAttribute(QLatin1String("kdenlive_info"))) {
            // This is a pre 19.x custom effect, adjust param values
            // First backup effect in legacy folder
            QDir dir(QFileInfo(path).absoluteDir());
            if (!dir.mkpath(QStringLiteral("legacy"))) {
                // Cannot create the legacy folder, abort
                qWarning() << "Could not create old effects backup folder" << dir.absolutePath();
                results.second = path;
                return results;
            }
            currentEffect.removeAttribute(QLatin1String("kdenlive_info"));
            effectAdjusted = true;
            QDomNodeList params = currentEffect.elementsByTagName(QLatin1String("parameter"));
            for (int j = 0; j < params.count(); ++j) {
                QDomNode node = params.item(j);
                if (node.isNull()) {
                    continue;
                }
                QDomElement param = node.toElement();
                if (param.hasAttribute(QLatin1String("factor")) && (param.attribute(QLatin1String("type")) == QLatin1String("simplekeyframe") ||
                                                                    param.attribute(QLatin1String("type")) == QLatin1String("animated"))) {
                    // This is an old style effect, adjust current and default values
                    QString currentValue;
                    if (!param.hasAttribute(QLatin1String("value"))) {
                        currentValue = param.attribute(QLatin1String("keyframes"));
                    } else {
                        currentValue = param.attribute(QLatin1String("value"));
                    }
                    ok = false;
                    int factor = param.attribute(QLatin1String("factor")).toInt(&ok);
                    if (ok) {
                        double defaultVal = param.attribute(QLatin1String("default")).toDouble() / factor;
                        param.setAttribute(QLatin1String("default"), QString::number(defaultVal));
                        if (currentValue.contains(QLatin1Char('='))) {
                            QStringList valueStr = currentValue.split(QLatin1Char(';'));
                            QStringList resultStr;
                            for (const QString &val : std::as_const(valueStr)) {
                                if (val.contains(QLatin1Char('='))) {
                                    QString frame = val.section(QLatin1Char('='), 0, 0);
                                    QString frameVal = val.section(QLatin1Char('='), 1);
                                    double v = frameVal.toDouble() / factor;
                                    resultStr << QStringLiteral("%1=%2").arg(frame).arg(v);
                                } else {
                                    double v = val.toDouble() / factor;
                                    resultStr << QString::number(v);
                                }
                            }
                            param.setAttribute(QLatin1String("value"), resultStr.join(QLatin1Char(';')));
                        }
                    }
                }
            }
        }
    }
    if (effectAdjusted) {
        QDir dir(QFileInfo(path).absoluteDir());
        dir.cd(QStringLiteral("legacy"));
        QFile file(path);
        if (!file.copy(dir.absoluteFilePath(QFileInfo(file).fileName()))) {
            // Cannot copy the backup file
            qWarning() << "Could not copy old effect to" << dir.absoluteFilePath(QFileInfo(file).fileName());
            results.second = path;
            return results;
        }
        if (file.open(QFile::WriteOnly | QFile::Truncate)) {
            QTextStream out(&file);
            out << doc.toString();
        } else {
            KMessageBox::error(QApplication::activeWindow(), i18n("Cannot write to file %1", file.fileName()));
        }
        file.close();
        results.first = path;
    }
    return results;
}

void EffectsRepository::deleteEffect(const QString &id)
{
    if (!exists(id)) {
        return;
    }
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/effects/"));
    QFile file(dir.absoluteFilePath(id + QStringLiteral(".xml")));
    if (!file.exists()) {
        file.setFileName(dir.absoluteFilePath(QStringUtils::getCleanFileName(id) + QStringLiteral(".xml")));
    }
    if (file.exists()) {
        file.remove();
    }
    m_assets.erase(id);
}

bool EffectsRepository::isAudioEffect(const QString &assetId) const
{
    if (m_assets.count(assetId) > 0) {
        AssetListType::AssetType type = m_assets.at(assetId).type;
        return AssetListWidget::isAudioType(type);
    }
    return false;
}

bool EffectsRepository::isTextEffect(const QString &assetId) const
{
    if (m_assets.count(assetId) > 0) {
        if (m_assets.at(assetId).type == AssetListType::AssetType::Text) {
            return true;
        }
    }
    return false;
}

QStringList EffectsRepository::loadAeJsonEffects()
{
    QStringList loadedIds;
    const QString mltTag = QStringLiteral("placebo.shader");
    if (!exists(mltTag)) {
        qDebug() << "AE JSON: placebo.shader MLT service not available, skipping ae_*.json loading";
        return loadedIds;
    }

    const QStringList dirs = assetDirs();
    int loaded = 0;
    for (const QString &dir : dirs) {
        QDir current_dir(dir);
        // Also scan subdirectories (e.g. effects/placebo/)
        QStringList subDirs = current_dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        QStringList searchDirs;
        searchDirs << dir;
        for (const QString &sub : std::as_const(subDirs)) {
            searchDirs << current_dir.absoluteFilePath(sub);
        }

        for (const QString &searchDir : std::as_const(searchDirs)) {
            QDir sdir(searchDir);
            // ae_*: After Effects ports shipped with the fork; gen_*: shaders converted by mcp-kdenlive (Shadertoy)
            const QStringList jsonFiles = sdir.entryList({QStringLiteral("ae_*.json"), QStringLiteral("gen_*.json")}, QDir::Files);
            for (const QString &file : jsonFiles) {
                const QString path = sdir.absoluteFilePath(file);
                QFile f(path);
                if (!f.open(QIODevice::ReadOnly)) {
                    qWarning() << "AE JSON: cannot open" << path;
                    continue;
                }
                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
                f.close();
                if (doc.isNull()) {
                    qWarning() << "AE JSON: parse error in" << path << err.errorString();
                    continue;
                }
                QJsonObject obj = doc.object();

                // Skip non-implemented effects
                const QString status = obj.value(QStringLiteral("status")).toString();
                if (status != QLatin1String("implemented")) {
                    continue;
                }

                const QString effectId = obj.value(QStringLiteral("effectId")).toString();
                const QString displayName = obj.value(QStringLiteral("displayName")).toString();
                const QString description = obj.value(QStringLiteral("description")).toString();
                const QString author = obj.value(QStringLiteral("author")).toString();
                const QString shaderText = obj.value(QStringLiteral("shader")).toString();

                if (effectId.isEmpty() || shaderText.isEmpty()) {
                    qWarning() << "AE JSON: missing effectId or shader in" << path;
                    continue;
                }

                // Build QDomDocument in memory
                QDomDocument xmlDoc;
                QDomElement effect = xmlDoc.createElement(QStringLiteral("effect"));
                effect.setAttribute(QStringLiteral("tag"), mltTag);
                effect.setAttribute(QStringLiteral("id"), effectId);
                xmlDoc.appendChild(effect);

                // <name>
                QDomElement nameEl = xmlDoc.createElement(QStringLiteral("name"));
                nameEl.appendChild(xmlDoc.createTextNode(displayName));
                effect.appendChild(nameEl);

                // <description>
                QDomElement descEl = xmlDoc.createElement(QStringLiteral("description"));
                descEl.appendChild(xmlDoc.createTextNode(description));
                effect.appendChild(descEl);

                // <author>
                QDomElement authorEl = xmlDoc.createElement(QStringLiteral("author"));
                authorEl.appendChild(xmlDoc.createTextNode(author));
                effect.appendChild(authorEl);

                // shader_path (fixed, empty)
                QDomElement shaderPathParam = xmlDoc.createElement(QStringLiteral("parameter"));
                shaderPathParam.setAttribute(QStringLiteral("type"), QStringLiteral("fixed"));
                shaderPathParam.setAttribute(QStringLiteral("name"), QStringLiteral("shader_path"));
                shaderPathParam.setAttribute(QStringLiteral("default"), QString());
                effect.appendChild(shaderPathParam);

                // shader_text (fixed, contains shader code)
                QDomElement shaderTextParam = xmlDoc.createElement(QStringLiteral("parameter"));
                shaderTextParam.setAttribute(QStringLiteral("type"), QStringLiteral("fixed"));
                shaderTextParam.setAttribute(QStringLiteral("name"), QStringLiteral("shader_text"));
                shaderTextParam.setAttribute(QStringLiteral("default"), shaderText);
                effect.appendChild(shaderTextParam);

                // User-visible parameters
                const QJsonArray params = obj.value(QStringLiteral("params")).toArray();
                for (const QJsonValue &pv : params) {
                    const QJsonObject p = pv.toObject();
                    const QString pName = p.value(QStringLiteral("name")).toString();
                    const QString pType = p.value(QStringLiteral("type")).toString();
                    const QString pDisplayName = p.value(QStringLiteral("displayName")).toString();

                    QDomElement param = xmlDoc.createElement(QStringLiteral("parameter"));
                    param.setAttribute(QStringLiteral("type"), pType);
                    param.setAttribute(QStringLiteral("name"), QStringLiteral("shader_param.") + pName);

                    if (pType == QLatin1String("color")) {
                        // Color picker: JSON default is [R, G, B] (0-255) → "0xRRGGBBff"
                        param.setAttribute(QStringLiteral("type"), QStringLiteral("color"));
                        const QJsonArray defArr = p.value(QStringLiteral("default")).toArray();
                        int cr = defArr.size() > 0 ? defArr[0].toInt() : 0;
                        int cg = defArr.size() > 1 ? defArr[1].toInt() : 0;
                        int cb = defArr.size() > 2 ? defArr[2].toInt() : 0;
                        param.setAttribute(
                            QStringLiteral("default"),
                            QStringLiteral("0x%1%2%3ff").arg(cr, 2, 16, QLatin1Char('0')).arg(cg, 2, 16, QLatin1Char('0')).arg(cb, 2, 16, QLatin1Char('0')));
                        if (p.value(QStringLiteral("alpha")).toBool()) {
                            param.setAttribute(QStringLiteral("alpha"), QStringLiteral("1"));
                        }
                    } else if (pType == QLatin1String("curve")) {
                        // Curve widget: generates bezier_spline parameter + hidden point params for shader
                        // JSON format: { "type": "curve", "name": "curve_rgb", "displayName": "RGB Curve",
                        //                "default": "0;0#0;0#0.1;0.1|0.9;0.9#1;1#1;1", "depends": "channel" }
                        // bezier_spline format: h1_x;h1_y#p_x;p_y#h2_x;h2_y|... (handle_left # point # handle_right)
                        param.setAttribute(QStringLiteral("type"), QStringLiteral("bezier_spline"));
                        const QString defCurve = p.value(QStringLiteral("default")).toString();
                        param.setAttribute(QStringLiteral("default"), defCurve.isEmpty() ? QStringLiteral("0;0#0;0#0.1;0.1|0.9;0.9#1;1#1;1") : defCurve);
                        const QString depends = p.value(QStringLiteral("depends")).toString();
                        if (!depends.isEmpty()) {
                            param.setAttribute(QStringLiteral("depends"), QStringLiteral("shader_param.") + depends);
                        }
                        // Note: The shader receives the curve as a string in shader_param.{name}
                        // filter_placebo_shader.c parses it and expands to curve_num_points, curve_p0_x, curve_p0_y, etc.
                    } else if (pType == QLatin1String("list")) {
                        param.setAttribute(QStringLiteral("default"), p.value(QStringLiteral("default")).toString());
                        param.setAttribute(QStringLiteral("paramlist"), p.value(QStringLiteral("paramlist")).toString());
                        // paramlistdisplay goes as child element
                        QDomElement pld = xmlDoc.createElement(QStringLiteral("paramlistdisplay"));
                        pld.appendChild(xmlDoc.createTextNode(p.value(QStringLiteral("paramlistdisplay")).toString()));
                        param.appendChild(pld);
                    } else {
                        // animated or constant numeric param
                        const QJsonValue defVal = p.value(QStringLiteral("default"));
                        if (defVal.isDouble()) {
                            param.setAttribute(QStringLiteral("default"), QString::number(defVal.toDouble()));
                        } else {
                            param.setAttribute(QStringLiteral("default"), defVal.toString());
                        }
                        if (p.contains(QStringLiteral("min"))) {
                            param.setAttribute(QStringLiteral("min"), QString::number(p.value(QStringLiteral("min")).toDouble()));
                        }
                        if (p.contains(QStringLiteral("max"))) {
                            param.setAttribute(QStringLiteral("max"), QString::number(p.value(QStringLiteral("max")).toDouble()));
                        }
                        if (p.contains(QStringLiteral("decimals"))) {
                            param.setAttribute(QStringLiteral("decimals"), QString::number(p.value(QStringLiteral("decimals")).toInt()));
                        }
                        const QString suffix = p.value(QStringLiteral("suffix")).toString();
                        if (!suffix.isEmpty()) {
                            param.setAttribute(QStringLiteral("suffix"), suffix);
                        }
                    }

                    // Display name as <name> child element
                    QDomElement pNameEl = xmlDoc.createElement(QStringLiteral("name"));
                    pNameEl.appendChild(xmlDoc.createTextNode(pDisplayName));
                    param.appendChild(pNameEl);

                    effect.appendChild(param);
                }

                // Parse via existing infrastructure
                Info info;
                bool ok = parseInfoFromXml(effect, info);
                if (!ok) {
                    qWarning() << "AE JSON: parseInfoFromXml failed for" << effectId << "in" << path;
                    continue;
                }
                info.type = AssetListType::AssetType::Video;
                m_assets[effectId] = info;
                loadedIds << effectId;
                loaded++;
                qDebug() << "AE JSON: loaded" << effectId << "from" << path;
            }
        }
    }
    qDebug() << "AE JSON: loaded" << loaded << "effects from JSON files";
    return loadedIds;
}

const QStringList EffectsRepository::getAssetListByMltTag(const QString &mltTag) const
{
    if (m_assets.count(mltTag) > 0) {
        return {mltTag};
    }
    QStringList matches;
    for (auto &a : m_assets) {
        if (a.second.mltId == mltTag) {
            matches << a.first;
        }
    }
    return matches;
}
