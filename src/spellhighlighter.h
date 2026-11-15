// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QSyntaxHighlighter>

class SpellChecker;

// Underlines misspelled words in a scene. The marks are drawn by the text layout and are
// not part of the document, so they never count as an edit and never reach the files.
class SpellHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    // The highlighter belongs to the document and is deleted with it. The checker must
    // outlive the document.
    SpellHighlighter(QTextDocument *document, const SpellChecker *checker);

protected:
    void highlightBlock(const QString &text) override;

private:
    const SpellChecker *checker_;
};
