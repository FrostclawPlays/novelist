// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QWidget>

#include "project.h"

class QLabel;
class QListWidget;
class QPushButton;

// The list of snapshots of the open scene, newest first, with the actions on them. The panel
// only shows what it is given and reports what the writer asks for; MainWindow does the work.
class SnapshotsPanel : public QWidget {
    Q_OBJECT
public:
    struct Entry {
        Snapshot snapshot;
        int words = 0;
    };

    explicit SnapshotsPanel(QWidget *parent = nullptr);

    // sceneTitle is empty when no scene is open; then nothing can be done.
    void setScene(const QString &sceneTitle, const QList<Entry> &entries);
    int count() const;
    Snapshot selected() const;
    void select(int row);

    // The two lines shown for a snapshot: its label, and its time with the word count.
    static QString titleOf(const Snapshot &snapshot);
    static QString detailsOf(const Snapshot &snapshot, int words);

signals:
    void takeRequested();
    void compareRequested(const Snapshot &snapshot);
    void restoreRequested(const Snapshot &snapshot);
    void deleteRequested(const Snapshot &snapshot);

private:
    void updateButtons();
    void showContextMenu(const QPoint &pos);

    QLabel *heading_ = nullptr;
    QLabel *hint_ = nullptr;
    QListWidget *list_ = nullptr;
    QPushButton *takeButton_ = nullptr;
    QPushButton *compareButton_ = nullptr;
    QPushButton *restoreButton_ = nullptr;
    QPushButton *deleteButton_ = nullptr;
    QList<Entry> entries_;
    bool hasScene_ = false;
};
