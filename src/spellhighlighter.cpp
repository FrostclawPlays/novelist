// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "spellhighlighter.h"

#include <QColor>
#include <QTextCharFormat>

#include "spellchecker.h"

SpellHighlighter::SpellHighlighter(QTextDocument *document, const SpellChecker *checker)
    : QSyntaxHighlighter(document)
    , checker_(checker)
{
    connect(checker, &SpellChecker::changed, this, [this] { rehighlight(); });
}

void SpellHighlighter::highlightBlock(const QString &text)
{
    if (!checker_->isActive() || text.isEmpty())
        return;
    QTextCharFormat format;
    format.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
    format.setUnderlineColor(QColor(0xe0, 0x3e, 0x3e));
    for (const SpellChecker::Span &span : checker_->misspellings(text))
        setFormat(span.start, span.length, format);
}
