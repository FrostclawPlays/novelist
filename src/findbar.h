// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QWidget>

#include "search.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

// The find and replace bar under the editor. It only collects the query and the
// options and reports button presses; the main window does the searching, so the
// same bar works in focus mode.
class FindBar : public QWidget {
    Q_OBJECT
public:
    explicit FindBar(QWidget *parent = nullptr);

    SearchOptions options() const;
    void setQuery(const QString &text);
    void setReplacement(const QString &text);
    void setOptions(bool matchCase, bool wholeWords, bool regex);

    void focusFind();
    // A short message beside the buttons. Errors are drawn in the warning color.
    void setStatus(const QString &text, bool error = false);

signals:
    void queryChanged();
    void findNextRequested();
    void findPreviousRequested();
    void findAllRequested();
    void replaceRequested();
    void replaceAllInSceneRequested();
    void replaceAllInManuscriptRequested();
    void closeRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QLineEdit *findEdit_;
    QLineEdit *replaceEdit_;
    QCheckBox *matchCaseBox_;
    QCheckBox *wholeWordsBox_;
    QCheckBox *regexBox_;
    QLabel *statusLabel_;
};
