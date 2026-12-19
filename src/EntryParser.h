// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Entry.h"

struct ParsedEntry {
    Entry entry;
    QString original;
};

class EntryParser final {
public:
    static ParsedEntry parse(const QString &line, const QDate &createdLocalDate);
};
