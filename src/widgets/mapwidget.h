/*
    SPDX-FileCopyrightText: 2026 D-Ogi

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QCache>
#include <QImage>
#include <QNetworkAccessManager>
#include <QWidget>
#include <memory>

class AssetParameterModel;

/** @class MapWidget
    @brief Interactive slippy map preview for the Map Clip generator.

    Fetches raster tiles via HTTP (OpenStreetMap by default), displays them
    in a small embedded widget, and lets the user pan (drag) and zoom (wheel)
    to choose a map center and zoom level. Emits signals when these change.
 */
class MapWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MapWidget(QWidget *parent = nullptr);
    ~MapWidget() override;

    double centerLat() const { return m_centerLat; }
    double centerLon() const { return m_centerLon; }
    void setCenter(double lat, double lon);

    int zoom() const { return m_zoom; }
    void setZoom(int zoom);

    void setProviderUrl(const QString &urlTemplate, const QString &subdomains = QString());

    /** Connect this widget to an AssetParameterModel (mapclip effect).
     *  Reads initial lat/lon/zoom, and syncs bidirectionally on changes. */
    void connectToModel(const std::shared_ptr<AssetParameterModel> &model);

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

Q_SIGNALS:
    void centerChanged(double lat, double lon);
    void zoomChanged(int zoom);
    /** Emitted when the user drags/zooms the map — requests writing a param to the model. */
    void requestParamChange(const QString &name, const QString &value);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void fetchTile(int z, int x, int y);
    void updateTiles();
    QString buildTileUrl(int z, int x, int y) const;
    QPointF geoToWidget(double lon, double lat) const;
    QPair<double, double> widgetToGeo(const QPointF &pos) const;
    void onModelDataChanged();

    static double lonToTileX(double lon, int zoom);
    static double latToTileY(double lat, int zoom);
    static double tileXToLon(double x, int zoom);
    static double tileYToLat(double y, int zoom);

    /** Pack z/x/y into a single 64-bit key for the tile cache. */
    static quint64 tileKey(int z, int x, int y);

    double m_centerLat = 52.2297;
    double m_centerLon = 21.0122;
    int m_zoom = 12;

    QString m_urlTemplate = QStringLiteral("https://tile.openstreetmap.org/{z}/{x}/{y}.png");
    QString m_subdomains;
    int m_subdomainIndex = 0;

    QNetworkAccessManager *m_nam;
    QCache<quint64, QImage> m_tileCache;

    bool m_dragging = false;
    QPoint m_dragStart;
    double m_dragStartLat = 0;
    double m_dragStartLon = 0;

    std::shared_ptr<AssetParameterModel> m_model;
    bool m_updatingFromModel = false;

    static constexpr int TILE_SIZE = 256;
    static constexpr int MIN_ZOOM = 1;
    static constexpr int MAX_ZOOM = 19;
};
