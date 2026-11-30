// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "editorwidget.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QScreen>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTimer>

#include "search.h"
#include "spellchecker.h"

EditorWidget::EditorWidget(QWidget *parent)
    : QTextEdit(parent)
{
    // Pasted text arrives as plain text, so formatting from web pages and
    // other programs never leaks into the manuscript.
    setAcceptRichText(false);
    setFrameShape(QFrame::NoFrame);
    setPlaceholderText(tr("Start writing…"));

    connect(this, &QTextEdit::cursorPositionChanged, this, [this] {
        if (typewriter_ && hasFocus())
            QTimer::singleShot(0, this, &EditorWidget::centerOnCursor);
    });
    updateMargins();
}

void EditorWidget::setTypewriterMode(bool on)
{
    typewriter_ = on;
    if (on)
        centerOnCursor();
}

void EditorWidget::setColumnWidth(int pixels)
{
    columnWidth_ = pixels;
    updateMargins();
}

void EditorWidget::centerOnCursor()
{
    const int delta = cursorRect().center().y() - viewport()->height() / 2;
    if (qAbs(delta) > 1)
        verticalScrollBar()->setValue(verticalScrollBar()->value() + delta);
}

void EditorWidget::setHighlights(const QList<QPair<int, int>> &ranges)
{
    QList<ExtraSelection> selections;
    selections.reserve(ranges.size());
    QTextCharFormat format;
    format.setBackground(QColor(255, 204, 0, 90));  // see-through, so it reads on light and dark themes
    for (const auto &range : ranges) {
        ExtraSelection selection;
        selection.cursor = QTextCursor(document());
        selection.cursor.setPosition(range.first);
        selection.cursor.setPosition(range.first + range.second, QTextCursor::KeepAnchor);
        selection.format = format;
        selections.append(selection);
    }
    setExtraSelections(selections);
}

void EditorWidget::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu *menu = buildContextMenu(event->pos());
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(event->globalPos());
}

QMenu *EditorWidget::buildContextMenu(const QPoint &viewportPos)
{
    QMenu *menu = createStandardContextMenu(viewportPos);

    if (spell_ && spell_->isActive() && !isReadOnly()) {
        const QTextCursor under = cursorForPosition(viewportPos);
        const QTextBlock block = under.block();
        const int offset = under.position() - block.position();
        for (const SpellChecker::Span &span : spell_->misspellings(block.text())) {
            if (offset < span.start || offset > span.start + span.length)
                continue;
            const int start = block.position() + span.start;
            const int length = span.length;
            const QString word = block.text().mid(span.start, span.length);

            QAction *first = menu->actions().value(0);
            const QStringList suggestions = spell_->suggestions(word);
            for (const QString &suggestion : suggestions) {
                QAction *action = new QAction(suggestion, menu);
                QFont bold = action->font();
                bold.setBold(true);
                action->setFont(bold);
                connect(action, &QAction::triggered, this, [this, start, length, suggestion] {
                    SearchOptions options;
                    options.replacement = suggestion;
                    Search::replaceMatches(document(), {Search::Match{start, length, {}}}, options);
                });
                menu->insertAction(first, action);
            }
            if (suggestions.isEmpty()) {
                QAction *none = new QAction(tr("No suggestions"), menu);
                none->setEnabled(false);
                menu->insertAction(first, none);
            }
            menu->insertSeparator(first);
            QAction *add = new QAction(tr("Add \"%1\" to Project Dictionary").arg(word), menu);
            connect(add, &QAction::triggered, this, [this, word] { spell_->addWord(word); });
            menu->insertAction(first, add);
            QAction *ignore = new QAction(tr("Ignore All"), menu);
            connect(ignore, &QAction::triggered, this, [this, word] { spell_->ignoreWord(word); });
            menu->insertAction(first, ignore);
            menu->insertSeparator(first);
            break;
        }
    }
    return menu;
}

void EditorWidget::resizeEvent(QResizeEvent *event)
{
    QTextEdit::resizeEvent(event);
    updateMargins();
}

void EditorWidget::updateMargins()
{
    const int side = columnWidth_ > 0 ? qMax(0, (width() - columnWidth_) / 2) : 0;
    setViewportMargins(side, 0, side, 0);
}

void EditorWidget::prepareDocument(QTextDocument *doc, const QFont &font)
{
    const bool undoWasEnabled = doc->isUndoRedoEnabled();
    doc->setUndoRedoEnabled(false);  // formatting must not become an undo step
    doc->setDefaultFont(font);
    doc->setDocumentMargin(36);

    QTextBlockFormat blockFormat;
    blockFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    blockFormat.setBottomMargin(10);
    QTextCursor cursor(doc);
    cursor.select(QTextCursor::Document);
    cursor.mergeBlockFormat(blockFormat);

    // Empty space below the last line lets typewriter scrolling keep the cursor
    // centered even while typing at the very end of a scene.
    const QScreen *screen = QGuiApplication::primaryScreen();
    const int screenHeight = screen ? screen->availableGeometry().height() : 900;
    QTextFrameFormat frameFormat = doc->rootFrame()->frameFormat();
    frameFormat.setBottomMargin(screenHeight / 2);
    doc->rootFrame()->setFrameFormat(frameFormat);

    doc->setUndoRedoEnabled(undoWasEnabled);
}
