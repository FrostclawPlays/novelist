// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QTreeWidget>

#include "project.h"

// Chapters (top level) containing scenes. Drag and drop and Alt+Up/Down keep
// the two-level shape: scenes can move between chapters but never become
// top-level, and chapters never nest.
class ManuscriptTree : public QTreeWidget {
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole,
        KindRole = Qt::UserRole + 1,
        WordsRole = Qt::UserRole + 2,
        SynopsisRole = Qt::UserRole + 3,
    };
    enum Kind { ChapterKind = 0, SceneKind = 1 };

    // Qt keeps this enum protected; the alias lets callers and tests name it.
    using DropPosition = QAbstractItemView::DropIndicatorPosition;

    explicit ManuscriptTree(QWidget *parent = nullptr);

    void setChapters(const QList<ChapterNode> &chapters, const QHash<QString, int> &wordCounts);
    QList<ChapterNode> chapters() const;

    QTreeWidgetItem *addChapter(const QString &title, const QString &id, int index = -1);
    QTreeWidgetItem *addScene(QTreeWidgetItem *chapter, const QString &title, const QString &id,
                              int index = -1);

    static bool isChapter(const QTreeWidgetItem *item);
    static QString idOf(const QTreeWidgetItem *item);
    QString currentSceneId() const;
    QTreeWidgetItem *itemForId(const QString &id) const;
    QTreeWidgetItem *firstScene() const;

    void setWordCount(const QString &sceneId, int words);
    int totalWords() const;
    int wordsOf(const QTreeWidgetItem *item) const;

    // Moves the current item one step. Scenes cross into the neighboring
    // chapter at the edges. Emits structureChanged() when something moved.
    void moveCurrent(int delta);

    // Works out where a drop should land. Returns false for drops that would
    // break the two-level shape. The index is the final position among the
    // destination's children after the dragged item has been removed.
    bool resolveDrop(QTreeWidgetItem *dragged, QTreeWidgetItem *target, DropPosition position,
                     QTreeWidgetItem **destParent, int *destIndex) const;

    void moveItemTo(QTreeWidgetItem *item, QTreeWidgetItem *newParent, int indexAfterRemoval);

signals:
    void sceneSelected(const QString &id);
    void structureChanged();
    void titleEdited();

protected:
    void dropEvent(QDropEvent *event) override;
    void startDrag(Qt::DropActions supportedActions) override;

private:
    void applyFlags(QTreeWidgetItem *item) const;
    void refreshChapterTotals();
    void onItemChanged(QTreeWidgetItem *item, int column);

    bool building_ = false;
};
