// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "snapshotspanel.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

SnapshotsPanel::SnapshotsPanel(QWidget *parent)
    : QWidget(parent)
{
    heading_ = new QLabel;
    heading_->setObjectName(QStringLiteral("snapshotHeading"));
    heading_->setWordWrap(true);

    list_ = new QListWidget;
    list_->setObjectName(QStringLiteral("snapshotList"));
    list_->setContextMenuPolicy(Qt::CustomContextMenu);
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    list_->setUniformItemSizes(true);

    hint_ = new QLabel(tr("A snapshot keeps a copy of this scene as it is now. Later you can compare the scene "
                          "with it, or restore it."));
    hint_->setObjectName(QStringLiteral("snapshotHint"));
    hint_->setWordWrap(true);
    hint_->setEnabled(false);

    takeButton_ = new QPushButton(tr("Take Snapshot…"));
    takeButton_->setObjectName(QStringLiteral("takeSnapshotButton"));
    compareButton_ = new QPushButton(tr("Compare…"));
    compareButton_->setObjectName(QStringLiteral("compareSnapshotButton"));
    restoreButton_ = new QPushButton(tr("Restore…"));
    restoreButton_->setObjectName(QStringLiteral("restoreSnapshotButton"));
    deleteButton_ = new QPushButton(tr("Delete…"));
    deleteButton_->setObjectName(QStringLiteral("deleteSnapshotButton"));

    auto *row = new QHBoxLayout;
    row->addWidget(compareButton_);
    row->addWidget(restoreButton_);
    row->addWidget(deleteButton_);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addWidget(heading_);
    layout->addWidget(takeButton_);
    layout->addWidget(list_, 1);
    layout->addWidget(hint_);
    layout->addLayout(row);

    connect(takeButton_, &QPushButton::clicked, this, &SnapshotsPanel::takeRequested);
    connect(compareButton_, &QPushButton::clicked, this, [this] {
        if (selected().isValid())
            emit compareRequested(selected());
    });
    connect(restoreButton_, &QPushButton::clicked, this, [this] {
        if (selected().isValid())
            emit restoreRequested(selected());
    });
    connect(deleteButton_, &QPushButton::clicked, this, [this] {
        if (selected().isValid())
            emit deleteRequested(selected());
    });
    connect(list_, &QListWidget::itemSelectionChanged, this, &SnapshotsPanel::updateButtons);
    // Double-click only: itemActivated also fires on a single click under desktop settings
    // that open items with one click, which would open a comparison every time a row is selected.
    connect(list_, &QListWidget::itemDoubleClicked, this, [this] {
        if (selected().isValid())
            emit compareRequested(selected());
    });
    connect(list_, &QWidget::customContextMenuRequested, this, &SnapshotsPanel::showContextMenu);

    setScene(QString(), {});
}

QString SnapshotsPanel::titleOf(const Snapshot &snapshot)
{
    return snapshot.label.isEmpty() ? tr("Untitled snapshot") : snapshot.label;
}

QString SnapshotsPanel::detailsOf(const Snapshot &snapshot, int words)
{
    const QString when = QLocale().toString(snapshot.time.toLocalTime(), QLocale::ShortFormat);
    const QString count = words == 1 ? tr("1 word") : tr("%L1 words").arg(words);
    return tr("%1 · %2").arg(when, count);
}

void SnapshotsPanel::setScene(const QString &sceneTitle, const QList<Entry> &entries)
{
    const QString keep = selected().fileName;
    hasScene_ = !sceneTitle.isEmpty();
    entries_ = hasScene_ ? entries : QList<Entry>();

    heading_->setText(hasScene_ ? tr("Snapshots of “%1”").arg(sceneTitle) : tr("Open a scene to see its snapshots."));
    list_->clear();
    int row = -1;
    for (int i = 0; i < entries_.size(); ++i) {
        const Entry &entry = entries_.at(i);
        auto *item = new QListWidgetItem(titleOf(entry.snapshot) + QLatin1Char('\n')
                                         + detailsOf(entry.snapshot, entry.words));
        item->setToolTip(titleOf(entry.snapshot) + QLatin1Char('\n')
                         + QLocale().toString(entry.snapshot.time.toLocalTime(), QLocale::LongFormat));
        list_->addItem(item);
        if (entry.snapshot.fileName == keep)
            row = i;
    }
    if (row >= 0)
        list_->setCurrentRow(row);
    hint_->setVisible(hasScene_ && entries_.isEmpty());
    list_->setVisible(!(hasScene_ && entries_.isEmpty()));
    updateButtons();
}

int SnapshotsPanel::count() const
{
    return entries_.size();
}

Snapshot SnapshotsPanel::selected() const
{
    const int row = list_->currentRow();
    if (row < 0 || row >= entries_.size() || list_->selectedItems().isEmpty())
        return {};
    return entries_.at(row).snapshot;
}

void SnapshotsPanel::select(int row)
{
    list_->setCurrentRow(row);
}

void SnapshotsPanel::updateButtons()
{
    const bool any = selected().isValid();
    takeButton_->setEnabled(hasScene_);
    compareButton_->setEnabled(any);
    restoreButton_->setEnabled(any);
    deleteButton_->setEnabled(any);
}

void SnapshotsPanel::showContextMenu(const QPoint &pos)
{
    if (!list_->itemAt(pos))
        return;
    QMenu menu(this);
    menu.addAction(tr("Compare with the Scene…"), this, [this] {
        if (selected().isValid())
            emit compareRequested(selected());
    });
    menu.addAction(tr("Restore…"), this, [this] {
        if (selected().isValid())
            emit restoreRequested(selected());
    });
    menu.addSeparator();
    menu.addAction(tr("Delete…"), this, [this] {
        if (selected().isValid())
            emit deleteRequested(selected());
    });
    menu.exec(list_->viewport()->mapToGlobal(pos));
}
