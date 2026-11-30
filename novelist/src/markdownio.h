// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QString>

class QTextDocument;

// Reading and writing scene text as CommonMark.
//
// QTextDocument::toMarkdown() does not escape special characters, so prose such
// as "<slowly>", "1. Not a list", "---" or "2*3*4" does not survive a save and
// reload. This writer escapes them. It supports what a manuscript needs:
// paragraphs, headings, bold, italic, hard line breaks, and horizontal rules.
// Lists, block quotes, code, links, and images are flattened to plain
// paragraphs of their text. Empty paragraphs are not stored, because Markdown
// cannot represent them.
namespace MarkdownIO {

// Replaces the content of doc with the parsed Markdown.
void fromMarkdown(QTextDocument *doc, const QString &markdown);

// Serializes doc. Each paragraph is re-parsed and compared with the document. A
// paragraph whose bold or italic cannot be expressed in CommonMark (for example
// italic that begins mid-word next to punctuation) is written as plain text, and
// *simplified is set to true. The words themselves are never changed.
QString toMarkdown(const QTextDocument *doc, bool *simplified = nullptr);

// Escapes a single line of text (a title, an author, a chapter name) so it can
// sit inside a heading or between emphasis markers without being interpreted.
// Whitespace runs collapse to single spaces.
QString escapeText(const QString &text);

// The text a save and reload cycle preserves: blocks joined by newlines, each
// line trimmed, empty paragraphs dropped. Used to verify serialization.
QString storedPlainText(const QTextDocument *doc);

}  // namespace MarkdownIO
