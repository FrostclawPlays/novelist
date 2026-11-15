// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "snapshotcomparedialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollBar>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QVBoxLayout>

#include "markdownio.h"

namespace {

QString counted(int n, const QString &one, const QString &many)
{
    return (n == 1 ? one : many).arg(n);
}

struct Colors {
    QColor removedText;
    QColor removedFill;
    QColor addedText;
    QColor addedFill;
};

// Strikethrough and underline carry the meaning, so the colors only support it.
Colors colorsFor(const QPalette &palette)
{
    if (palette.color(QPalette::Base).lightness() < 128)
        return {QColor(0xffb4b4), QColor(0x5c2323), QColor(0xb6f0c3), QColor(0x1f4d2b)};
    return {QColor(0x8a1c1c), QColor(0xfbd5d5), QColor(0x14532d), QColor(0xd3f0d3)};
}

}  // namespace

QString SnapshotCompareDialog::plainText(const QString &markdown)
{
    QTextDocument doc;
    MarkdownIO::fromMarkdown(&doc, markdown);
    QString text = doc.toPlainText();
    text.replace(QChar(0x2028), QLatin1Char('\n'));  // a hard line break reads as a line break
    return text;
}

SnapshotCompareDialog::SnapshotCompareDialog(const QString &sceneTitle, const QString &snapshotName,
                                             const QString &snapshotMarkdown, const QString &currentMarkdown,
                                             const QFont &font, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("snapshotCompareDialog"));
    setWindowTitle(tr("Compare “%1” with a snapshot").arg(sceneTitle));
    resize(820, 640);

    result_ = Diff::compare(plainText(snapshotMarkdown), plainText(currentMarkdown));
    onlyFormatting_ = result_.identical() && snapshotMarkdown != currentMarkdown;

    auto *title = new QLabel(tr("Snapshot: %1").arg(snapshotName));
    title->setObjectName(QStringLiteral("compareTitle"));
    summary_ = new QLabel;
    summary_->setObjectName(QStringLiteral("compareSummary"));
    summary_->setWordWrap(true);

    const Colors colors = colorsFor(palette());
    auto *legend = new QLabel(
        tr("<span style=\"background-color:%1; color:%2; text-decoration:line-through\"> Removed since the snapshot </span>"
           "&nbsp;&nbsp;"
           "<span style=\"background-color:%3; color:%4; text-decoration:underline\"> Added since the snapshot </span>")
            .arg(colors.removedFill.name(), colors.removedText.name(), colors.addedFill.name(), colors.addedText.name()));
    legend->setTextFormat(Qt::RichText);

    view_ = new QTextEdit;
    view_->setObjectName(QStringLiteral("diffView"));
    view_->setReadOnly(true);
    view_->setUndoRedoEnabled(false);
    view_->setAcceptRichText(false);

    previous_ = new QPushButton(tr("&Previous Change"));
    previous_->setObjectName(QStringLiteral("previousChangeButton"));
    next_ = new QPushButton(tr("&Next Change"));
    next_->setObjectName(QStringLiteral("nextChangeButton"));
    position_ = new QLabel;
    position_->setObjectName(QStringLiteral("changePosition"));
    auto *restore = new QPushButton(tr("&Restore This Snapshot…"));
    restore->setObjectName(QStringLiteral("restoreFromCompareButton"));
    auto *close = new QPushButton(tr("Close"));
    close->setObjectName(QStringLiteral("closeCompareButton"));
    close->setDefault(true);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(previous_);
    buttons->addWidget(next_);
    buttons->addWidget(position_);
    buttons->addStretch();
    buttons->addWidget(restore);
    buttons->addWidget(close);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(title);
    layout->addWidget(summary_);
    layout->addWidget(legend);
    layout->addWidget(view_, 1);
    layout->addLayout(buttons);

    connect(previous_, &QPushButton::clicked, this, [this] { goToChange(-1); });
    connect(next_, &QPushButton::clicked, this, [this] { goToChange(1); });
    connect(restore, &QPushButton::clicked, this, [this] { done(RestoreRequested); });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);

    fill(font);
    summary_->setText(summary());
    updateButtons();
}

QString SnapshotCompareDialog::summary() const
{
    if (onlyFormatting_)
        return tr("The words are the same. Only bold or italic differs.");
    if (result_.identical())
        return tr("The scene is the same as this snapshot.");
    QString text = tr("%1: %2 added, %3 removed.")
                       .arg(counted(result_.changes, tr("%1 change"), tr("%1 changes")),
                            counted(result_.wordsAdded, tr("%1 word"), tr("%1 words")),
                            counted(result_.wordsRemoved, tr("%1 word"), tr("%1 words")));
    if (result_.approximate)
        text += tr(" The two versions differ too much to compare word by word, so large blocks are shown.");
    return text;
}

void SnapshotCompareDialog::fill(const QFont &font)
{
    const Colors colors = colorsFor(palette());
    QTextCharFormat plain;
    QTextCharFormat removed;
    removed.setForeground(colors.removedText);
    removed.setBackground(colors.removedFill);
    removed.setFontStrikeOut(true);
    QTextCharFormat added;
    added.setForeground(colors.addedText);
    added.setBackground(colors.addedFill);
    added.setFontUnderline(true);

    view_->document()->setDefaultFont(font);
    view_->clear();
    QTextCursor cursor(view_->document());
    bool inChange = false;
    for (const Diff::Piece &piece : result_.pieces) {
        const bool changed = piece.op != Diff::Op::Equal;
        if (changed && !inChange)
            starts_.append(cursor.position());
        inChange = changed;
        cursor.insertText(piece.text, piece.op == Diff::Op::Equal ? plain : piece.op == Diff::Op::Delete ? removed : added);
    }
    QTextBlockFormat spacing;
    spacing.setBottomMargin(10);
    spacing.setLineHeight(140, QTextBlockFormat::ProportionalHeight);
    QTextCursor all(view_->document());
    all.select(QTextCursor::Document);
    all.mergeBlockFormat(spacing);

    QTextCursor home(view_->document());
    view_->setTextCursor(home);
}

void SnapshotCompareDialog::goToChange(int delta)
{
    if (starts_.isEmpty())
        return;
    int target = current_ < 0 ? (delta > 0 ? 0 : starts_.size() - 1) : current_ + delta;
    target = qBound(0, target, int(starts_.size()) - 1);
    current_ = target;
    QTextCursor cursor(view_->document());
    cursor.setPosition(starts_.at(target));
    view_->setTextCursor(cursor);
    const QRect rect = view_->cursorRect();
    QScrollBar *bar = view_->verticalScrollBar();
    bar->setValue(bar->value() + rect.top() - view_->viewport()->height() / 3);
    updateButtons();
}

void SnapshotCompareDialog::updateButtons()
{
    previous_->setEnabled(!starts_.isEmpty() && current_ > 0);
    next_->setEnabled(!starts_.isEmpty() && current_ < starts_.size() - 1);
    position_->setText(starts_.isEmpty() ? QString()
                                         : tr("Change %1 of %2").arg(qMax(current_ + 1, 0)).arg(starts_.size()));
    if (current_ < 0 && !starts_.isEmpty())
        position_->setText(tr("%1 to review").arg(counted(starts_.size(), tr("%1 change"), tr("%1 changes"))));
}
