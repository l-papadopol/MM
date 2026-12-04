// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "logbook/AdifLogbook.h"
#include <QString>

class StationProfile;

namespace QLogStore {
int append(const LogbookEntry &entry, QString &error, LogbookEntry *committed = nullptr,
           const StationProfile *draft = nullptr);
}
