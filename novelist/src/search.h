// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <functional>

#include "project.h"

class QTextDocument;

struct SearchOptions {
    QString query;
    QString replacement;
    bool matchCase = false;
    bool wholeWords = false;
    bool regex = false;
};

// Searching and replacing in scene text. Everything works on QTextDocuments, so a
// replacement keeps the bold and italic of the text it replaces, and the scene
// is stored afterwards through the normal Markdown writer.
namespace Search {

struct Match {
    int start = 0;       // document position of the first character
    int length = 0;
    QStringList groups;  // the whole match, then the capture groups
};

// The regular expression behind a search. A plain query is escaped: straight quotes
// also match curly ones, so a query typed with ' finds text pasted with an apostrophe.
// Whole-word searches treat an apostrophe between letters (don't, o'clock) as part
// of the word. An empty query gives an empty pattern, which finds nothing. A bad
// regular expression gives an invalid expression, with the reason in *error.
QRegularExpression pattern(const SearchOptions &options, QString *error = nullptr);

// Every non-empty match, in document order. A match never spans paragraphs.
// limit <= 0 means no limit.
QList<Match> findAll(const QTextDocument *doc, const QRegularExpression &re, int limit = 0);

// The first match that starts at or after `from`, or with `backward` the last match
// that starts before `from`.
bool findFrom(const QTextDocument *doc, const QRegularExpression &re, int from, bool backward, Match *out);

// The replacement text for one match. With a regular expression, \1 to \9 insert
// capture groups, \0 the whole match, and \\ a backslash. Otherwise it is literal.
QString expandReplacement(const QString &replacement, const QStringList &groups, bool regex);

// Replaces the given matches (ascending, from findAll) as one undo step. Each
// replacement takes the character format of the first character it replaces.
void replaceMatches(QTextDocument *doc, const QList<Match> &matches, const SearchOptions &options);

// Replaces every match in the document. Returns how many there were.
int replaceAll(QTextDocument *doc, const SearchOptions &options);

// Words that sit around a match, for a results list.
struct Hit {
    QString sceneId;
    QString chapterTitle;
    QString sceneTitle;
    int ordinal = 0;  // 0-based number of the match inside its scene
    Match match;
    QString before;
    QString text;
    QString after;
};

// Scenes in manuscript order. A scene that has an entry in `open` is searched in that
// document (which may hold unsaved edits); the others are read from `markdown`.
QList<Hit> findInScenes(const QList<ChapterNode> &chapters, const QHash<QString, QString> &markdown,
                        const QHash<QString, QTextDocument *> &open, const QRegularExpression &re,
                        int limit = 5000);

struct ReplaceReport {
    int matches = 0;
    int scenes = 0;
    int simplified = 0;  // scenes stored without bold or italic (see MarkdownIO::toMarkdown)
    QStringList sceneIds;
};

// Replaces in every scene. Open documents are edited in place (undoable); the others
// are rewritten in `markdown`. beforeChange is called with the id of each scene that
// is about to change, so the caller can keep a copy of it.
ReplaceReport replaceInScenes(const QList<ChapterNode> &chapters, QHash<QString, QString> *markdown,
                              const QHash<QString, QTextDocument *> &open, const SearchOptions &options,
                              const std::function<void(const QString &sceneId)> &beforeChange = {});

}  // namespace Search
