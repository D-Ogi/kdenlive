/*
    SPDX-FileCopyrightText: 2026 D-Ogi

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "mapwidget.h"

#include "assets/model/assetparametermodel.hpp"

#include <QMouseEvent>
#include <QNetworkReply>
#include <QPainter>
#include <QWheelEvent>

#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ─── Tile math (Slippy Map / Web Mercator) ──────────────────────────

double MapWidget::lonToTileX(double lon, int zoom)
{
    return (lon + 180.0) / 360.0 * (1 << zoom);
}

double MapWidget::latToTileY(double lat, int zoom)
{
    double latRad = lat * M_PI / 180.0;
    return (1.0 - std::log(std::tan(latRad) + 1.0 / std::cos(latRad)) / M_PI) / 2.0 * (1 << zoom);
}

double MapWidget::tileXToLon(double x, int zoom)
{
    return x / (1 << zoom) * 360.0 - 180.0;
}

double MapWidget::tileYToLat(double y, int zoom)
{
    double n = M_PI - 2.0 * M_PI * y / (1 << zoom);
    return std::atan(std::sinh(n)) * 180.0 / M_PI;
}

quint64 MapWidget::tileKey(int z, int x, int y)
{
    return (static_cast<quint64>(z) << 40) | (static_cast<quint64>(x & 0xFFFFF) << 20) | static_cast<quint64>(y & 0xFFFFF);
}

// ─── Construction ───────────────────────────────────────────────────

MapWidget::MapWidget(QWidget *parent)
    : QWidget(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_tileCache(200) // ~200 tiles in memory
{
    setMouseTracking(false);
    setCursor(Qt::OpenHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

MapWidget::~MapWidget() = default;

// ─── Public setters ─────────────────────────────────────────────────

void MapWidget::setCenter(double lat, double lon)
{
    lat = qBound(-85.0511, lat, 85.0511);
    lon = qBound(-180.0, lon, 180.0);
    if (qFuzzyCompare(m_centerLat, lat) && qFuzzyCompare(m_centerLon, lon)) {
        return;
    }
    m_centerLat = lat;
    m_centerLon = lon;
    update();
    Q_EMIT centerChanged(m_centerLat, m_centerLon);
}

void MapWidget::setZoom(int zoom)
{
    zoom = qBound(MIN_ZOOM, zoom, MAX_ZOOM);
    if (m_zoom == zoom) {
        return;
    }
    m_zoom = zoom;
    update();
    Q_EMIT zoomChanged(m_zoom);
}

void MapWidget::setProviderUrl(const QString &urlTemplate, const QString &subdomains)
{
    m_urlTemplate = urlTemplate;
    m_subdomains = subdomains;
    m_tileCache.clear();
    update();
}

// ─── Size hints ─────────────────────────────────────────────────────

QSize MapWidget::minimumSizeHint() const
{
    return QSize(200, 150);
}

QSize MapWidget::sizeHint() const
{
    return QSize(400, 220);
}

// ─── Coordinate conversions (geo <-> widget pixel) ──────────────────

QPointF MapWidget::geoToWidget(double lon, double lat) const
{
    double cx = lonToTileX(m_centerLon, m_zoom);
    double cy = latToTileY(m_centerLat, m_zoom);
    double px = lonToTileX(lon, m_zoom);
    double py = latToTileY(lat, m_zoom);
    double widgetCx = width() / 2.0;
    double widgetCy = height() / 2.0;
    return QPointF(widgetCx + (px - cx) * TILE_SIZE, widgetCy + (py - cy) * TILE_SIZE);
}

QPair<double, double> MapWidget::widgetToGeo(const QPointF &pos) const
{
    double cx = lonToTileX(m_centerLon, m_zoom);
    double cy = latToTileY(m_centerLat, m_zoom);
    double widgetCx = width() / 2.0;
    double widgetCy = height() / 2.0;
    double tx = cx + (pos.x() - widgetCx) / TILE_SIZE;
    double ty = cy + (pos.y() - widgetCy) / TILE_SIZE;
    return qMakePair(tileYToLat(ty, m_zoom), tileXToLon(tx, m_zoom));
}

// ─── Tile URL building ──────────────────────────────────────────────

QString MapWidget::buildTileUrl(int z, int x, int y) const
{
    QString url = m_urlTemplate;
    url.replace(QLatin1String("{z}"), QString::number(z));
    url.replace(QLatin1String("{x}"), QString::number(x));
    url.replace(QLatin1String("{y}"), QString::number(y));
    if (!m_subdomains.isEmpty()) {
        QChar sub = m_subdomains.at(m_subdomainIndex % m_subdomains.size());
        url.replace(QLatin1String("{s}"), sub);
    }
    return url;
}

// ─── Tile fetching ──────────────────────────────────────────────────

void MapWidget::fetchTile(int z, int x, int y)
{
    quint64 key = tileKey(z, x, y);
    if (m_tileCache.contains(key)) {
        return;
    }

    // Insert a placeholder (empty image) to avoid duplicate requests
    m_tileCache.insert(key, new QImage());

    QString url = buildTileUrl(z, x, y);
    QNetworkRequest request{QUrl(url)};
    request.setRawHeader("User-Agent", "Kdenlive/MapWidget");

    QNetworkReply *reply = m_nam->get(request);

    // Capture z/x/y for the reply handler
    reply->setProperty("tile_key", QVariant::fromValue(key));

    connect(reply, &QNetworkReply::finished, this, [this, reply, key]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            // Remove placeholder on error so it can be retried
            m_tileCache.remove(key);
            return;
        }
        QImage img;
        if (img.loadFromData(reply->readAll())) {
            m_tileCache.insert(key, new QImage(img));
            update();
        } else {
            m_tileCache.remove(key);
        }
    });
}

void MapWidget::updateTiles()
{
    // Calculate visible tile range
    double cx = lonToTileX(m_centerLon, m_zoom);
    double cy = latToTileY(m_centerLat, m_zoom);

    int tilesH = (width() / TILE_SIZE) / 2 + 2;
    int tilesV = (height() / TILE_SIZE) / 2 + 2;

    int centerTileX = static_cast<int>(std::floor(cx));
    int centerTileY = static_cast<int>(std::floor(cy));

    int maxTile = (1 << m_zoom) - 1;

    for (int dx = -tilesH; dx <= tilesH; dx++) {
        for (int dy = -tilesV; dy <= tilesV; dy++) {
            int tx = centerTileX + dx;
            int ty = centerTileY + dy;
            // Wrap X (longitude wraps), clamp Y
            if (ty < 0 || ty > maxTile) continue;
            tx = ((tx % (maxTile + 1)) + (maxTile + 1)) % (maxTile + 1);
            fetchTile(m_zoom, tx, ty);
        }
    }
}

// ─── Painting ───────────────────────────────────────────────────────

void MapWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // Background
    p.fillRect(rect(), QColor(220, 220, 220));

    // Fetch any missing tiles
    updateTiles();

    // Center in tile coordinates
    double cx = lonToTileX(m_centerLon, m_zoom);
    double cy = latToTileY(m_centerLat, m_zoom);

    double widgetCx = width() / 2.0;
    double widgetCy = height() / 2.0;

    // Fractional offset of the center tile
    double fracX = cx - std::floor(cx);
    double fracY = cy - std::floor(cy);

    int centerTileX = static_cast<int>(std::floor(cx));
    int centerTileY = static_cast<int>(std::floor(cy));

    int tilesH = (width() / TILE_SIZE) / 2 + 2;
    int tilesV = (height() / TILE_SIZE) / 2 + 2;
    int maxTile = (1 << m_zoom) - 1;

    // Draw tiles
    for (int dx = -tilesH; dx <= tilesH; dx++) {
        for (int dy = -tilesV; dy <= tilesV; dy++) {
            int tx = centerTileX + dx;
            int ty = centerTileY + dy;
            if (ty < 0 || ty > maxTile) continue;
            tx = ((tx % (maxTile + 1)) + (maxTile + 1)) % (maxTile + 1);

            quint64 key = tileKey(m_zoom, tx, ty);
            QImage *img = m_tileCache.object(key);
            if (img && !img->isNull()) {
                double px = widgetCx + (dx - fracX) * TILE_SIZE;
                double py = widgetCy + (dy - fracY) * TILE_SIZE;
                p.drawImage(QRectF(px, py, TILE_SIZE, TILE_SIZE), *img);
            }
        }
    }

    // Crosshair at center
    p.setRenderHint(QPainter::Antialiasing);
    QPen crossPen(QColor(220, 50, 50, 160));
    crossPen.setWidthF(2.0);
    p.setPen(crossPen);
    int chSize = 12;
    p.drawLine(QPointF(widgetCx - chSize, widgetCy), QPointF(widgetCx + chSize, widgetCy));
    p.drawLine(QPointF(widgetCx, widgetCy - chSize), QPointF(widgetCx, widgetCy + chSize));

    // Bottom info bar
    QRectF barRect(0, height() - 22, width(), 22);
    p.fillRect(barRect, QColor(0, 0, 0, 140));

    p.setPen(Qt::white);
    QFont infoFont = font();
    infoFont.setPixelSize(11);
    p.setFont(infoFont);

    QChar degChar(0x00B0);
    QString latDir = m_centerLat >= 0 ? QStringLiteral("N") : QStringLiteral("S");
    QString lonDir = m_centerLon >= 0 ? QStringLiteral("E") : QStringLiteral("W");
    QString coordText = QStringLiteral("%1%2%3, %4%5%6 | Z%7")
                            .arg(std::abs(m_centerLat), 0, 'f', 4)
                            .arg(degChar)
                            .arg(latDir)
                            .arg(std::abs(m_centerLon), 0, 'f', 4)
                            .arg(degChar)
                            .arg(lonDir)
                            .arg(m_zoom);
    p.drawText(barRect.adjusted(6, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, coordText);

    // Attribution (right side)
    QFont attrFont = font();
    attrFont.setPixelSize(9);
    p.setFont(attrFont);
    p.setPen(QColor(200, 200, 200, 200));
    p.drawText(barRect.adjusted(0, 0, -4, 0), Qt::AlignVCenter | Qt::AlignRight, QStringLiteral("OpenStreetMap"));
}

// ─── Mouse interaction ──────────────────────────────────────────────

void MapWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStart = event->pos();
        m_dragStartLat = m_centerLat;
        m_dragStartLon = m_centerLon;
        setCursor(Qt::ClosedHandCursor);
        event->accept();
    }
}

void MapWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging) {
        return;
    }

    QPoint delta = event->pos() - m_dragStart;

    // Convert pixel delta to tile-coordinate delta, then to geo delta
    double tilesDx = -delta.x() / static_cast<double>(TILE_SIZE);
    double tilesDy = -delta.y() / static_cast<double>(TILE_SIZE);

    double startTileX = lonToTileX(m_dragStartLon, m_zoom);
    double startTileY = latToTileY(m_dragStartLat, m_zoom);

    double newLon = tileXToLon(startTileX + tilesDx, m_zoom);
    double newLat = tileYToLat(startTileY + tilesDy, m_zoom);

    setCenter(newLat, newLon);
    event->accept();
}

void MapWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        setCursor(Qt::OpenHandCursor);
        event->accept();
    }
}

void MapWidget::wheelEvent(QWheelEvent *event)
{
    // Re-center at mouse position before zoom
    QPointF mousePos = event->position();
    auto [geoLat, geoLon] = widgetToGeo(mousePos);

    int oldZoom = m_zoom;
    int steps = event->angleDelta().y() / 120;
    int newZoom = qBound(MIN_ZOOM, m_zoom + steps, MAX_ZOOM);
    if (newZoom == oldZoom) {
        event->accept();
        return;
    }

    m_zoom = newZoom;

    // After zoom, the geo point under the mouse should stay in place.
    // Calculate where the mouse geo-point now maps in tile coords at new zoom,
    // and adjust center so it still falls at mousePos.
    double mouseTileX = lonToTileX(geoLon, m_zoom);
    double mouseTileY = latToTileY(geoLat, m_zoom);

    double widgetCx = width() / 2.0;
    double widgetCy = height() / 2.0;

    double offsetTilesX = (mousePos.x() - widgetCx) / TILE_SIZE;
    double offsetTilesY = (mousePos.y() - widgetCy) / TILE_SIZE;

    double newCenterTileX = mouseTileX - offsetTilesX;
    double newCenterTileY = mouseTileY - offsetTilesY;

    m_centerLon = tileXToLon(newCenterTileX, m_zoom);
    m_centerLat = tileYToLat(newCenterTileY, m_zoom);
    m_centerLat = qBound(-85.0511, m_centerLat, 85.0511);
    m_centerLon = qBound(-180.0, m_centerLon, 180.0);

    update();
    Q_EMIT zoomChanged(m_zoom);
    Q_EMIT centerChanged(m_centerLat, m_centerLon);
    event->accept();
}

// ─── Model integration ──────────────────────────────────────────────

void MapWidget::connectToModel(const std::shared_ptr<AssetParameterModel> &model)
{
    m_model = model;
    if (!model) return;

    // Read initial values from model
    m_updatingFromModel = true;
    for (int i = 0; i < model->rowCount(); ++i) {
        QModelIndex idx = model->index(i, 0);
        QString name = model->data(idx, AssetParameterModel::NameRole).toString();
        if (name == QLatin1String("center_lat")) {
            double v = model->data(idx, AssetParameterModel::ValueRole).toDouble();
            m_centerLat = qBound(-85.0511, v, 85.0511);
        } else if (name == QLatin1String("center_lon")) {
            double v = model->data(idx, AssetParameterModel::ValueRole).toDouble();
            m_centerLon = qBound(-180.0, v, 180.0);
        } else if (name == QLatin1String("zoom")) {
            int v = qRound(model->data(idx, AssetParameterModel::ValueRole).toDouble());
            m_zoom = qBound(MIN_ZOOM, v, MAX_ZOOM);
        }
    }
    m_updatingFromModel = false;
    update();

    // When model changes (e.g. keyframe interpolation on timeline scrub), update display
    connect(model.get(), &AssetParameterModel::dataChanged, this, &MapWidget::onModelDataChanged);

    // When user drags/zooms the map widget, write back to model
    connect(this, &MapWidget::centerChanged, this, [this](double lat, double lon) {
        if (m_updatingFromModel) return;
        Q_EMIT requestParamChange(QStringLiteral("center_lat"), QString::number(lat, 'f', 6));
        Q_EMIT requestParamChange(QStringLiteral("center_lon"), QString::number(lon, 'f', 6));
    });

    connect(this, &MapWidget::zoomChanged, this, [this](int z) {
        if (m_updatingFromModel) return;
        Q_EMIT requestParamChange(QStringLiteral("zoom"), QString::number(z));
    });
}

void MapWidget::onModelDataChanged()
{
    if (!m_model) return;
    m_updatingFromModel = true;

    for (int i = 0; i < m_model->rowCount(); ++i) {
        QModelIndex idx = m_model->index(i, 0);
        QString name = m_model->data(idx, AssetParameterModel::NameRole).toString();
        if (name == QLatin1String("center_lat")) {
            double v = m_model->data(idx, AssetParameterModel::ValueRole).toDouble();
            m_centerLat = qBound(-85.0511, v, 85.0511);
        } else if (name == QLatin1String("center_lon")) {
            double v = m_model->data(idx, AssetParameterModel::ValueRole).toDouble();
            m_centerLon = qBound(-180.0, v, 180.0);
        } else if (name == QLatin1String("zoom")) {
            int v = qRound(m_model->data(idx, AssetParameterModel::ValueRole).toDouble());
            m_zoom = qBound(MIN_ZOOM, v, MAX_ZOOM);
        }
    }

    m_updatingFromModel = false;
    update(); // repaint with new position
}
