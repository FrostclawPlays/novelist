// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "findbar.h"

#include <QCheckBox>
#include <QColor>
#include <QEvent>
#include <QGuiApplication>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QToolButton>

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("findBar"));
    setAutoFillBackground(true);

    findEdit_ = new QLineEdit;
    findEdit_->setObjectName(QStringLiteral("findEdit"));
    findEdit_->setPlaceholderText(tr("Find"));
    findEdit_->setClearButtonEnabled(true);
    replaceEdit_ = new QLineEdit;
    replaceEdit_->setObjectName(QStringLiteral("replaceEdit"));
    replaceEdit_->setPlaceholderText(tr("Replace with"));
    replaceEdit_->setClearButtonEnabled(true);

    auto *previous = new QPushButton(tr("Previous"));
    previous->setObjectName(QStringLiteral("previousButton"));
    previous->setToolTip(tr("Find the previous match (Shift+F3)"));
    auto *next = new QPushButton(tr("Next"));
    next->setObjectName(QStringLiteral("nextButton"));
    next->setToolTip(tr("Find the next match (F3 or Enter)"));
    auto *findAll = new QPushButton(tr("Find All"));
    findAll->setObjectName(QStringLiteral("findAllButton"));
    findAll->setToolTip(tr("List every match in the manuscript"));

    matchCaseBox_ = new QCheckBox(tr("Match case"));
    matchCaseBox_->setObjectName(QStringLiteral("matchCaseBox"));
    wholeWordsBox_ = new QCheckBox(tr("Whole words"));
    wholeWordsBox_->setObjectName(QStringLiteral("wholeWordsBox"));
    regexBox_ = new QCheckBox(tr("Regular expression"));
    regexBox_->setObjectName(QStringLiteral("regexBox"));
    regexBox_->setToolTip(tr("In the replacement, \\1 to \\9 insert the groups of the match."));

    auto *replace = new QPushButton(tr("Replace"));
    replace->setObjectName(QStringLiteral("replaceButton"));
    replace->setToolTip(tr("Replace the selected match and move to the next one"));
    auto *replaceScene = new QPushButton(tr("Replace All in Scene"));
    replaceScene->setObjectName(QStringLiteral("replaceSceneButton"));
    replaceScene->setToolTip(tr("Replace every match in this scene (Ctrl+Z undoes it)"));
    auto *replaceManuscript = new QPushButton(tr("Replace All in Manuscript"));
    replaceManuscript->setObjectName(QStringLiteral("replaceManuscriptButton"));
    replaceManuscript->setToolTip(tr("Replace every match in every scene"));

    auto *close = new QToolButton;
    close->setObjectName(QStringLiteral("closeButton"));
    close->setText(QStringLiteral("✕"));
    close->setAutoRaise(true);
    close->setToolTip(tr("Close (Esc)"));

    statusLabel_ = new QLabel;
    statusLabel_->setObjectName(QStringLiteral("statusLabel"));

    auto *grid = new QGridLayout(this);
    grid->setContentsMargins(8, 6, 8, 6);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(4);
    grid->addWidget(findEdit_, 0, 0);
    grid->addWidget(previous, 0, 1);
    grid->addWidget(next, 0, 2);
    grid->addWidget(findAll, 0, 3);
    grid->addWidget(matchCaseBox_, 0, 4);
    grid->addWidget(wholeWordsBox_, 0, 5);
    grid->addWidget(regexBox_, 0, 6);
    grid->addWidget(close, 0, 7);
    grid->addWidget(replaceEdit_, 1, 0);
    grid->addWidget(replace, 1, 1, 1, 2);
    grid->addWidget(replaceScene, 1, 3, 1, 2);
    grid->addWidget(replaceManuscript, 1, 5, 1, 2);
    grid->addWidget(statusLabel_, 2, 0, 1, 8);
    grid->setColumnStretch(0, 1);

    connect(findEdit_, &QLineEdit::textChanged, this, &FindBar::queryChanged);
    connect(matchCaseBox_, &QCheckBox::toggled, this, &FindBar::queryChanged);
    connect(wholeWordsBox_, &QCheckBox::toggled, this, &FindBar::queryChanged);
    connect(regexBox_, &QCheckBox::toggled, this, &FindBar::queryChanged);
    connect(findEdit_, &QLineEdit::returnPressed, this, [this] {
        if (QGuiApplication::keyboardModifiers() & Qt::ShiftModifier)
            emit findPreviousRequested();
        else
            emit findNextRequested();
    });
    connect(replaceEdit_, &QLineEdit::returnPressed, this, &FindBar::replaceRequested);
    connect(next, &QPushButton::clicked, this, &FindBar::findNextRequested);
    connect(previous, &QPushButton::clicked, this, &FindBar::findPreviousRequested);
    connect(findAll, &QPushButton::clicked, this, &FindBar::findAllRequested);
    connect(replace, &QPushButton::clicked, this, &FindBar::replaceRequested);
    connect(replaceScene, &QPushButton::clicked, this, &FindBar::replaceAllInSceneRequested);
    connect(replaceManuscript, &QPushButton::clicked, this, &FindBar::replaceAllInManuscriptRequested);
    connect(close, &QToolButton::clicked, this, &FindBar::closeRequested);

    findEdit_->installEventFilter(this);
    replaceEdit_->installEventFilter(this);
    setTabOrder(findEdit_, replaceEdit_);
    hide();
}

SearchOptions FindBar::options() const
{
    SearchOptions o;
    o.query = findEdit_->text();
    o.replacement = replaceEdit_->text();
    o.matchCase = matchCaseBox_->isChecked();
    o.wholeWords = wholeWordsBox_->isChecked();
    o.regex = regexBox_->isChecked();
    return o;
}

void FindBar::setQuery(const QString &text)
{
    findEdit_->setText(text);
}

void FindBar::setReplacement(const QString &text)
{
    replaceEdit_->setText(text);
}

void FindBar::setOptions(bool matchCase, bool wholeWords, bool regex)
{
    matchCaseBox_->setChecked(matchCase);
    wholeWordsBox_->setChecked(wholeWords);
    regexBox_->setChecked(regex);
}

void FindBar::focusFind()
{
    findEdit_->setFocus();
    findEdit_->selectAll();
}

void FindBar::setStatus(const QString &text, bool error)
{
    QPalette palette = statusLabel_->palette();
    palette.setColor(QPalette::WindowText, error ? QColor(0xc0, 0x39, 0x2b) : this->palette().color(QPalette::PlaceholderText));
    statusLabel_->setPalette(palette);
    statusLabel_->setText(text);
}

bool FindBar::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == findEdit_ || watched == replaceEdit_)
        && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
            // In focus mode Esc is a window shortcut that leaves full screen. Claim it here first.
            if (event->type() == QEvent::ShortcutOverride) {
                event->accept();
                return true;
            }
            emit closeRequested();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
