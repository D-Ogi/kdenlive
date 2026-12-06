/*
    SPDX-FileCopyrightText: 2026 D-Ogi

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "abstractparamwidget.hpp"

class MapWidget;

/** @class MapParamWidget
    @brief Effect-stack parameter widget that embeds an interactive map preview.

    The underlying value is stored as "lat;lon;zoom" (semicolon-separated).
    The widget displays a slippy-map tile view and allows the user to
    drag-to-pan, scroll-to-zoom, and click-to-set-center.
 */
class MapParamWidget : public AbstractParamWidget
{
    Q_OBJECT

public:
    MapParamWidget() = delete;
    MapParamWidget(std::shared_ptr<AssetParameterModel> model, QModelIndex index, QWidget *parent);

public Q_SLOTS:
    void slotShowComment(bool show) override;
    void slotRefresh() override;

private:
    MapWidget *m_mapWidget;
    bool m_blockSignals = false;

    /** Parse "lat;lon;zoom" string into components. */
    static bool parseValue(const QString &value, double &lat, double &lon, int &zoom);
    /** Format components into "lat;lon;zoom" string. */
    static QString formatValue(double lat, double lon, int zoom);
};
