/*
    SPDX-FileCopyrightText: 2026 Kdenlive scripting fork
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "core.h"

#include <mlt++/MltProfile.h>
#include <mlt++/MltService.h>

/** @brief Give a timeremap link the project profile when it has none yet.
 *
 * A link gets its profile from its chain only when the chain renders its first frame. The link's time_map keys
 * are times ("00:00:04.000=3.96"): parsed without a frame rate they all land on frame 0, and the parsed map is
 * what gets saved, so reading the map of a clip that was not rendered yet (one away from the playhead) turned
 * "00:00:00.000=0;00:00:04.000=3.96" into "0=3.96", a frozen frame. Call it before any read of the map. */
inline void ensureRemapLinkProfile(Mlt::Service &link)
{
    if (link.is_valid() && link.get_data("_profile") == nullptr) {
        mlt_service_set_profile(link.get_service(), pCore->getProjectProfile().get_profile());
    }
}
