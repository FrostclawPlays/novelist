// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QDialog>

class QTextBrowser;

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    AboutDialog(const QString &version, const QString &spellingStatus, QWidget *parent = nullptr);

    static QString html(const QString &version, const QString &spellingStatus);
    QString text() const;

private:
    QTextBrowser *browser_ = nullptr;
};
