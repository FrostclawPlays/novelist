// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QList>
#include <QPair>
#include <QTextEdit>

class QFont;
class QMenu;
class QTextDocument;
class SpellChecker;

// The writing surface. Each scene has its own QTextDocument (so undo history
// survives switching scenes); this widget adds typewriter scrolling and a
// centered, readable column.
class EditorWidget : public QTextEdit {
    Q_OBJECT
public:
    explicit EditorWidget(QWidget *parent = nullptr);

    bool typewriterMode() const { return typewriter_; }
    void setTypewriterMode(bool on);

    // Width of the text column in pixels; 0 uses the full widget width.
    int columnWidth() const { return columnWidth_; }
    void setColumnWidth(int pixels);

    void centerOnCursor();

    // Marks text ranges (start position and length) as search matches. Pass an
    // empty list to clear them.
    void setHighlights(const QList<QPair<int, int>> &ranges);

    // Lets the context menu offer corrections for misspelled words. The underlines
    // themselves come from a SpellHighlighter on each document. Pass null to turn the
    // menu entries off.
    void setSpellChecker(SpellChecker *checker) { spell_ = checker; }
    SpellChecker *spellChecker() const { return spell_; }

    // The right-click menu for a point in the viewport: the standard entries, with
    // corrections on top when the point is on a misspelled word. The caller owns the menu.
    QMenu *buildContextMenu(const QPoint &viewportPos);

    // Gives a freshly loaded scene document its typography. Call before
    // connecting change signals, because it edits block formats.
    static void prepareDocument(QTextDocument *doc, const QFont &font);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    void updateMargins();

    SpellChecker *spell_ = nullptr;
    bool typewriter_ = false;
    int columnWidth_ = 860;
};
