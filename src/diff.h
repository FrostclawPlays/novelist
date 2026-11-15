// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QList>
#include <QString>

// Comparing two versions of a scene, the way an editor shows tracked changes: which words
// were removed, which were added, and what stayed.
namespace Diff {

enum class Op { Equal, Delete, Insert };

struct Piece {
    Op op = Op::Equal;
    QString text;
};

// The result reads from the earlier text to the later one. Text in Equal and Delete pieces,
// joined in order, is the earlier text; Equal and Insert pieces make up the later text.
// Within a changed stretch the deleted text comes before the inserted text.
struct Result {
    QList<Piece> pieces;
    int changes = 0;       // how many separate stretches differ
    int wordsRemoved = 0;
    int wordsAdded = 0;
    // True when the texts differ so much that some changes are shown as one large block, where
    // a finer comparison would have kept words in common.
    bool approximate = false;

    bool identical() const { return changes == 0; }
};

// Compares paragraph by paragraph first, then word by word inside the paragraphs that differ.
// A single space between two changes is treated as part of the change, so a rewritten
// sentence reads as one removed and one added stretch instead of a scatter of single words.
Result compare(const QString &before, const QString &after);

QString beforeText(const Result &result);
QString afterText(const Result &result);

// The shortest list of edits that turns sequence a into sequence b (Myers' algorithm). The
// result holds one entry per element: Equal consumes one of each, Delete one of a, Insert one
// of b. When more than `maxEdits` edits would be needed, the middle part is returned as
// deletions followed by insertions and *exact is set to false.
QList<Op> editScript(const QList<int> &a, const QList<int> &b, bool *exact = nullptr, int maxEdits = 2500);

// The pieces of a text that compare() treats as units: words (with apostrophes and hyphens
// inside them), runs of spaces, single line breaks, and single punctuation marks. Joined
// together they give the text back.
QStringList tokens(const QString &text);
int wordCount(const QString &text);

}  // namespace Diff
