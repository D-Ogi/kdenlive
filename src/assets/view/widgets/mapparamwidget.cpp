/*
    SPDX-FileCopyrightText: 2026 D-Ogi

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "mapparamwidget.h"
#include "assets/model/assetparametermodel.hpp"
#include "widgets/mapwidget.h"

#include <QVBoxLayout>
#include <utility>

MapParamWidget::MapParamWidget(std::shared_ptr<AssetParameterModel> model, QModelIndex index, QWidget *parent)
    : AbstractParamWidget(std::move(model), index, parent)
    , m_mapWidget(new MapWidget(this))
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addWidget(m_mapWidget);

    // Initialize from model value
    slotRefresh();

    // When user pans the map, emit the composite value
    connect(m_mapWidget, &MapWidget::centerChanged, this, [this](double lat, double lon) {
        if (m_blockSignals) return;
        Q_EMIT valueChanged(m_index, formatValue(lat, lon, m_mapWidget->zoom()), true);
    });

    // When user zooms the map, emit the composite value
    connect(m_mapWidget, &MapWidget::zoomChanged, this, [this](int /*zoom*/) {
        if (m_blockSignals) return;
        Q_EMIT valueChanged(m_index, formatValue(m_mapWidget->centerLat(), m_mapWidget->centerLon(), m_mapWidget->zoom()), true);
    });
}

void MapParamWidget::slotRefresh()
{
    const QString value = m_model->data(m_index, AssetParameterModel::ValueRole).toString();
    double lat, lon;
    int zoom;
    if (parseValue(value, lat, lon, zoom)) {
        m_blockSignals = true;
        m_mapWidget->setCenter(lat, lon);
        m_mapWidget->setZoom(zoom);
        m_blockSignals = false;
    }
}

void MapParamWidget::slotShowComment(bool /*show*/) {}

bool MapParamWidget::parseValue(const QString &value, double &lat, double &lon, int &zoom)
{
    const QStringList parts = value.split(QLatin1Char(';'));
    if (parts.size() != 3) return false;
    bool okLat, okLon, okZoom;
    lat = parts[0].toDouble(&okLat);
    lon = parts[1].toDouble(&okLon);
    zoom = parts[2].toInt(&okZoom);
    return okLat && okLon && okZoom;
}

QString MapParamWidget::formatValue(double lat, double lon, int zoom)
{
    return QStringLiteral("%1;%2;%3").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6).arg(zoom);
}
