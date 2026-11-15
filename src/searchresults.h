// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QTreeWidget>

#include "search.h"

// The list that "Find All" fills: one row per scene with the matches under it.
// Clicking a match asks the main window to open that scene and select it.
class SearchResults : public QTreeWidget {
    Q_OBJECT
public:
    explicit SearchResults(QWidget *parent = nullptr);

    void setHits(const QList<Search::Hit> &hits);
    int hitCount() const { return hitCount_; }
    int sceneCount() const { return sceneCount_; }

signals:
    // ordinal is the 0-based number of the match inside the scene.
    void hitActivated(const QString &sceneId, int ordinal);

private:
    int hitCount_ = 0;
    int sceneCount_ = 0;
};
