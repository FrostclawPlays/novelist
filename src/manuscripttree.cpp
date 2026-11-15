// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "manuscripttree.h"

#include <QDropEvent>
#include <QHeaderView>
#include <QSignalBlocker>

ManuscriptTree::ManuscriptTree(QWidget *parent)
    : QTreeWidget(parent)
{
    setColumnCount(2);
    setHeaderLabels({tr("Manuscript"), tr("Words")});
    header()->setStretchLastSection(false);
    header()->setSectionResizeMode(0, QHeaderView::Stretch);
    header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::EditKeyPressed);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);
    setUniformRowHeights(true);

    connect(this, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem *current, QTreeWidgetItem *) {
                if (current && !isChapter(current))
                    emit sceneSelected(idOf(current));
            });
    connect(this, &QTreeWidget::itemChanged, this, &ManuscriptTree::onItemChanged);
}

bool ManuscriptTree::isChapter(const QTreeWidgetItem *item)
{
    return item && item->data(0, KindRole).toInt() == ChapterKind;
}

QString ManuscriptTree::idOf(const QTreeWidgetItem *item)
{
    return item ? item->data(0, IdRole).toString() : QString();
}

void ManuscriptTree::applyFlags(QTreeWidgetItem *item) const
{
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable
        | Qt::ItemIsDragEnabled;
    if (isChapter(item))
        flags |= Qt::ItemIsDropEnabled;
    item->setFlags(flags);
}

QTreeWidgetItem *ManuscriptTree::addChapter(const QString &title, const QString &id, int index)
{
    auto *item = new QTreeWidgetItem;
    item->setText(0, title);
    item->setData(0, IdRole, id);
    item->setData(0, KindRole, ChapterKind);
    item->setData(0, WordsRole, 0);
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    QFont font = item->font(0);
    font.setBold(true);
    item->setFont(0, font);
    applyFlags(item);
    if (index < 0 || index > topLevelItemCount())
        index = topLevelItemCount();
    insertTopLevelItem(index, item);
    item->setExpanded(true);
    return item;
}

QTreeWidgetItem *ManuscriptTree::addScene(QTreeWidgetItem *chapter, const QString &title,
                                          const QString &id, int index)
{
    auto *item = new QTreeWidgetItem;
    item->setText(0, title);
    item->setData(0, IdRole, id);
    item->setData(0, KindRole, SceneKind);
    item->setData(0, WordsRole, 0);
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    applyFlags(item);
    if (index < 0 || index > chapter->childCount())
        index = chapter->childCount();
    chapter->insertChild(index, item);
    chapter->setExpanded(true);
    return item;
}

void ManuscriptTree::setChapters(const QList<ChapterNode> &chapters, const QHash<QString, int> &wordCounts)
{
    building_ = true;
    {
        const QSignalBlocker blocker(this);
        clear();
        for (const ChapterNode &chapter : chapters) {
            QTreeWidgetItem *chapterItem = addChapter(chapter.title, chapter.id);
            for (const SceneNode &scene : chapter.scenes) {
                QTreeWidgetItem *sceneItem = addScene(chapterItem, scene.title, scene.id);
                sceneItem->setData(0, SynopsisRole, scene.synopsis);
                sceneItem->setToolTip(0, scene.synopsis);
                const int words = wordCounts.value(scene.id);
                sceneItem->setData(0, WordsRole, words);
                sceneItem->setText(1, QString::number(words));
            }
        }
        refreshChapterTotals();
    }
    building_ = false;
}

QList<ChapterNode> ManuscriptTree::chapters() const
{
    QList<ChapterNode> result;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        const QTreeWidgetItem *chapterItem = topLevelItem(i);
        ChapterNode chapter;
        chapter.id = idOf(chapterItem);
        chapter.title = chapterItem->text(0);
        for (int j = 0; j < chapterItem->childCount(); ++j) {
            const QTreeWidgetItem *sceneItem = chapterItem->child(j);
            SceneNode scene;
            scene.id = idOf(sceneItem);
            scene.title = sceneItem->text(0);
            scene.synopsis = sceneItem->data(0, SynopsisRole).toString();
            chapter.scenes.append(scene);
        }
        result.append(chapter);
    }
    return result;
}

QString ManuscriptTree::currentSceneId() const
{
    const QTreeWidgetItem *item = currentItem();
    return (item && !isChapter(item)) ? idOf(item) : QString();
}

QTreeWidgetItem *ManuscriptTree::itemForId(const QString &id) const
{
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem *chapterItem = topLevelItem(i);
        if (idOf(chapterItem) == id)
            return chapterItem;
        for (int j = 0; j < chapterItem->childCount(); ++j)
            if (idOf(chapterItem->child(j)) == id)
                return chapterItem->child(j);
    }
    return nullptr;
}

QTreeWidgetItem *ManuscriptTree::firstScene() const
{
    for (int i = 0; i < topLevelItemCount(); ++i)
        if (topLevelItem(i)->childCount() > 0)
            return topLevelItem(i)->child(0);
    return nullptr;
}

int ManuscriptTree::wordsOf(const QTreeWidgetItem *item) const
{
    return item ? item->data(0, WordsRole).toInt() : 0;
}

void ManuscriptTree::setWordCount(const QString &sceneId, int words)
{
    QTreeWidgetItem *item = itemForId(sceneId);
    if (!item || isChapter(item))
        return;
    const QSignalBlocker blocker(this);
    item->setData(0, WordsRole, words);
    item->setText(1, QString::number(words));
    refreshChapterTotals();
}

void ManuscriptTree::refreshChapterTotals()
{
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem *chapterItem = topLevelItem(i);
        int total = 0;
        for (int j = 0; j < chapterItem->childCount(); ++j)
            total += chapterItem->child(j)->data(0, WordsRole).toInt();
        chapterItem->setData(0, WordsRole, total);
        chapterItem->setText(1, QString::number(total));
    }
}

int ManuscriptTree::totalWords() const
{
    int total = 0;
    for (int i = 0; i < topLevelItemCount(); ++i)
        total += topLevelItem(i)->data(0, WordsRole).toInt();
    return total;
}

void ManuscriptTree::onItemChanged(QTreeWidgetItem *item, int column)
{
    if (building_ || column != 0)
        return;
    if (item->text(0).trimmed().isEmpty()) {
        const QSignalBlocker blocker(this);
        item->setText(0, isChapter(item) ? tr("Untitled chapter") : tr("Untitled scene"));
    }
    emit titleEdited();
}

void ManuscriptTree::moveItemTo(QTreeWidgetItem *item, QTreeWidgetItem *newParent, int indexAfterRemoval)
{
    const bool wasExpanded = item->isExpanded();
    {
        const QSignalBlocker blocker(this);  // moving is not a selection change
        if (QTreeWidgetItem *oldParent = item->parent())
            oldParent->removeChild(item);
        else
            takeTopLevelItem(indexOfTopLevelItem(item));

        if (newParent) {
            indexAfterRemoval = qBound(0, indexAfterRemoval, newParent->childCount());
            newParent->insertChild(indexAfterRemoval, item);
            newParent->setExpanded(true);
        } else {
            indexAfterRemoval = qBound(0, indexAfterRemoval, topLevelItemCount());
            insertTopLevelItem(indexAfterRemoval, item);
        }
        item->setExpanded(wasExpanded);
        setCurrentItem(item);
        refreshChapterTotals();
    }
}

void ManuscriptTree::moveCurrent(int delta)
{
    QTreeWidgetItem *item = currentItem();
    if (!item || delta == 0)
        return;
    QTreeWidgetItem *parent = item->parent();
    if (!parent) {
        const int target = indexOfTopLevelItem(item) + delta;
        if (target < 0 || target >= topLevelItemCount())
            return;
        moveItemTo(item, nullptr, target);
    } else {
        const int target = parent->indexOfChild(item) + delta;
        if (target >= 0 && target < parent->childCount()) {
            moveItemTo(item, parent, target);
        } else {
            const int chapterIndex = indexOfTopLevelItem(parent) + (delta < 0 ? -1 : 1);
            if (chapterIndex < 0 || chapterIndex >= topLevelItemCount())
                return;
            QTreeWidgetItem *neighbor = topLevelItem(chapterIndex);
            moveItemTo(item, neighbor, delta < 0 ? neighbor->childCount() : 0);
        }
    }
    emit structureChanged();
}

bool ManuscriptTree::resolveDrop(QTreeWidgetItem *dragged, QTreeWidgetItem *target, DropPosition position,
                                 QTreeWidgetItem **destParent, int *destIndex) const
{
    if (!dragged || dragged == target)
        return false;

    // Index of `item` among its siblings, corrected for the dragged item
    // leaving the list first.
    auto finalIndex = [&](QTreeWidgetItem *parent, int rawIndex) {
        if (dragged->parent() == parent) {
            const int sourceIndex = parent ? parent->indexOfChild(dragged) : indexOfTopLevelItem(dragged);
            if (sourceIndex < rawIndex)
                --rawIndex;
        }
        return rawIndex;
    };

    if (isChapter(dragged)) {
        if (!target) {
            *destParent = nullptr;
            *destIndex = finalIndex(nullptr, topLevelItemCount());
            return true;
        }
        QTreeWidgetItem *chapter = isChapter(target) ? target : target->parent();
        if (chapter == dragged)
            return false;
        const int chapterIndex = indexOfTopLevelItem(chapter);
        const bool before = isChapter(target) && position == QAbstractItemView::AboveItem;
        *destParent = nullptr;
        *destIndex = finalIndex(nullptr, before ? chapterIndex : chapterIndex + 1);
        return true;
    }

    if (!target)
        return false;
    if (isChapter(target)) {
        switch (position) {
        case QAbstractItemView::AboveItem: {
            const int chapterIndex = indexOfTopLevelItem(target);
            if (chapterIndex <= 0)
                return false;
            QTreeWidgetItem *previous = topLevelItem(chapterIndex - 1);
            *destParent = previous;
            *destIndex = finalIndex(previous, previous->childCount());
            return true;
        }
        case QAbstractItemView::BelowItem:
            *destParent = target;
            *destIndex = finalIndex(target, 0);
            return true;
        default:
            *destParent = target;
            *destIndex = finalIndex(target, target->childCount());
            return true;
        }
    }
    QTreeWidgetItem *parent = target->parent();
    const int targetIndex = parent->indexOfChild(target);
    *destParent = parent;
    *destIndex = finalIndex(parent, position == QAbstractItemView::AboveItem ? targetIndex : targetIndex + 1);
    return true;
}

void ManuscriptTree::startDrag(Qt::DropActions supportedActions)
{
    QTreeWidgetItem *item = currentItem();
    if (isChapter(item))
        item->setExpanded(false);
    QTreeWidget::startDrag(supportedActions);
}

void ManuscriptTree::dropEvent(QDropEvent *event)
{
    QTreeWidgetItem *dragged = currentItem();
    QTreeWidgetItem *target = itemAt(event->position().toPoint());
    QTreeWidgetItem *destParent = nullptr;
    int destIndex = 0;
    if (!resolveDrop(dragged, target, dropIndicatorPosition(), &destParent, &destIndex)) {
        // An ignored drop makes QDrag::exec() return without a move, so nothing is removed.
        event->ignore();
        stopAutoScroll();
        setState(NoState);
        viewport()->update();
        return;
    }
    moveItemTo(dragged, destParent, destIndex);

    // The move is done. Accept the event as a move and let the base class see it:
    // for an already accepted event QTreeWidget::dropEvent skips its own move and
    // records that the data was moved. Without that record, QAbstractItemView::startDrag
    // treats the drag as a move whose source rows must be deleted, and the dragged
    // scene or chapter disappears from the tree once the drag ends.
    event->setDropAction(Qt::MoveAction);
    event->accept();
    QTreeWidget::dropEvent(event);
    emit structureChanged();
}
