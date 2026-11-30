// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QWidget>

#include "project.h"

class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

// Side panel for characters, places, and notes. Edits are applied to an
// in-memory copy; the main window reads entries() when it saves.
class CodexPanel : public QWidget {
    Q_OBJECT
public:
    explicit CodexPanel(QWidget *parent = nullptr);

    void setEntries(const QList<CodexEntry> &entries);
    QList<CodexEntry> entries() const { return entries_; }

    // category is "Character", "Place", or "Note". Returns the new entry's id.
    QString addEntry(const QString &category, const QString &name);
    void removeEntry(const QString &id);
    QString currentId() const;

signals:
    void changed();
    void entryRemoved(const QString &id);

private:
    int indexOfId(const QString &id) const;
    void rebuildTree(const QString &selectId = QString());
    void onSelectionChanged();
    void onNameEdited(const QString &text);
    void onBodyEdited();
    void onRemoveClicked();

    QTreeWidget *tree_;
    QLineEdit *nameEdit_;
    QPlainTextEdit *bodyEdit_;
    QToolButton *addButton_;
    QPushButton *removeButton_;
    QList<CodexEntry> entries_;
    bool loading_ = false;
};
