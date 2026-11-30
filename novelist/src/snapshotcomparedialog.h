// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QDialog>
#include <QFont>
#include <QList>

#include "diff.h"

class QLabel;
class QPushButton;
class QTextEdit;

// Shows what changed between a snapshot and the scene as it is now: removed text struck
// through, added text underlined, and buttons to step from one change to the next.
class SnapshotCompareDialog : public QDialog {
    Q_OBJECT
public:
    // Returned by exec() when the writer asks to restore the snapshot.
    static constexpr int RestoreRequested = 2;

    // Both texts are the Markdown of the scene. The snapshot is the earlier text.
    SnapshotCompareDialog(const QString &sceneTitle, const QString &snapshotName, const QString &snapshotMarkdown,
                          const QString &currentMarkdown, const QFont &font, QWidget *parent = nullptr);

    const Diff::Result &result() const { return result_; }
    // True when the words are the same and only bold or italic differs.
    bool onlyFormattingDiffers() const { return onlyFormatting_; }
    QString summary() const;
    // Index (0-based) of the change last jumped to, or -1.
    int currentChange() const { return current_; }
    int changeCount() const { return starts_.size(); }
    void goToChange(int delta);

    // The text of a scene without Markdown marks, as it reads on the page.
    static QString plainText(const QString &markdown);

private:
    void fill(const QFont &font);
    void updateButtons();

    Diff::Result result_;
    bool onlyFormatting_ = false;
    QLabel *summary_ = nullptr;
    QLabel *position_ = nullptr;
    QTextEdit *view_ = nullptr;
    QPushButton *previous_ = nullptr;
    QPushButton *next_ = nullptr;
    QList<int> starts_;  // cursor position where each change begins
    int current_ = -1;
};
