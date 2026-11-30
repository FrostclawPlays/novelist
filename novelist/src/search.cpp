// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "search.h"

#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include "markdownio.h"

namespace Search {

namespace {

// Straight quotes in a plain query also match their curly forms.
QString quoteClass(QChar c)
{
    if (c == QLatin1Char('\''))
        return QStringLiteral("['‘’ʼ]");
    return QStringLiteral("[\"“”]");
}

QString plainPattern(const QString &query)
{
    QString out;
    QString segment;
    for (const QChar c : query) {
        if (c == QLatin1Char('\'') || c == QLatin1Char('"')) {
            out += QRegularExpression::escape(segment);
            segment.clear();
            out += quoteClass(c);
        } else {
            segment += c;
        }
    }
    return out + QRegularExpression::escape(segment);
}

QString lineBreaksToSpaces(QString text)
{
    text.replace(QChar::LineSeparator, QLatin1Char(' '));
    return text;
}

Hit makeHit(const QTextDocument *doc, const Match &match, int ordinal)
{
    constexpr int kBefore = 32;
    constexpr int kAfter = 48;
    Hit hit;
    hit.ordinal = ordinal;
    hit.match = match;
    const QTextBlock block = doc->findBlock(match.start);
    const QString text = block.text();
    const int offset = match.start - block.position();
    const int from = qMax(0, offset - kBefore);
    const int to = qMin(text.size(), offset + match.length + kAfter);
    hit.before = lineBreaksToSpaces(text.mid(from, offset - from));
    hit.text = lineBreaksToSpaces(text.mid(offset, match.length));
    hit.after = lineBreaksToSpaces(text.mid(offset + match.length, to - offset - match.length));
    if (from > 0)
        hit.before.prepend(QChar(0x2026));
    if (to < text.size())
        hit.after.append(QChar(0x2026));
    return hit;
}

// Gives the callback the document of every scene in order: the open one when there
// is one, otherwise a scratch document filled from the stored Markdown.
template <typename Fn>
void forEachScene(const QList<ChapterNode> &chapters, const QHash<QString, QString> &markdown,
                  const QHash<QString, QTextDocument *> &open, Fn &&fn)
{
    QTextDocument scratch;
    scratch.setUndoRedoEnabled(false);
    for (const ChapterNode &chapter : chapters) {
        for (const SceneNode &scene : chapter.scenes) {
            QTextDocument *doc = open.value(scene.id);
            if (!doc) {
                const QString text = markdown.value(scene.id);
                if (text.trimmed().isEmpty())
                    continue;
                MarkdownIO::fromMarkdown(&scratch, text);
                doc = &scratch;
            }
            if (!fn(chapter, scene, doc, doc == &scratch))
                return;
        }
    }
}

}  // namespace

QRegularExpression pattern(const SearchOptions &options, QString *error)
{
    if (error)
        error->clear();
    if (options.query.isEmpty())
        return QRegularExpression();  // empty pattern: findAll() finds nothing

    QString source = options.regex ? options.query : plainPattern(options.query);
    if (options.wholeWords) {
        source = QStringLiteral("(?<![\\p{L}\\p{N}_])(?<!\\p{L}['’])(?:%1)(?![\\p{L}\\p{N}_]|['’]\\p{L})")
                     .arg(source);
    }
    QRegularExpression::PatternOptions flags = QRegularExpression::UseUnicodePropertiesOption;
    if (!options.matchCase)
        flags |= QRegularExpression::CaseInsensitiveOption;
    const QRegularExpression re(source, flags);
    if (!re.isValid() && error)
        *error = re.errorString();
    return re;
}

QList<Match> findAll(const QTextDocument *doc, const QRegularExpression &re, int limit)
{
    QList<Match> matches;
    if (!re.isValid() || re.pattern().isEmpty())
        return matches;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const QString text = block.text();
        QRegularExpressionMatchIterator it = re.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            if (m.capturedLength() == 0)
                continue;
            matches.append({block.position() + int(m.capturedStart()), int(m.capturedLength()), m.capturedTexts()});
            if (limit > 0 && matches.size() >= limit)
                return matches;
        }
    }
    return matches;
}

bool findFrom(const QTextDocument *doc, const QRegularExpression &re, int from, bool backward, Match *out)
{
    const QList<Match> matches = findAll(doc, re);
    if (backward) {
        for (int i = matches.size() - 1; i >= 0; --i) {
            if (matches.at(i).start < from) {
                *out = matches.at(i);
                return true;
            }
        }
        return false;
    }
    for (const Match &m : matches) {
        if (m.start >= from) {
            *out = m;
            return true;
        }
    }
    return false;
}

QString expandReplacement(const QString &replacement, const QStringList &groups, bool regex)
{
    QString out;
    if (!regex) {
        out = replacement;
    } else {
        for (int i = 0; i < replacement.size(); ++i) {
            const QChar c = replacement.at(i);
            if (c != QLatin1Char('\\') || i + 1 >= replacement.size()) {
                out += c;
                continue;
            }
            const QChar next = replacement.at(i + 1);
            if (next == QLatin1Char('\\')) {
                out += QLatin1Char('\\');
                ++i;
            } else if (next.isDigit()) {
                const int group = next.digitValue();
                if (group < groups.size())
                    out += groups.at(group);
                ++i;
            } else {
                out += c;
            }
        }
    }
    // A replacement is one line of text; it must never split a paragraph.
    out.replace(QLatin1Char('\n'), QLatin1Char(' '));
    out.replace(QLatin1Char('\r'), QLatin1Char(' '));
    return out;
}

void replaceMatches(QTextDocument *doc, const QList<Match> &matches, const SearchOptions &options)
{
    if (matches.isEmpty())
        return;
    QTextCursor edit(doc);
    edit.beginEditBlock();
    for (int i = matches.size() - 1; i >= 0; --i) {  // from the end, so earlier positions stay valid
        const Match &match = matches.at(i);
        QTextCursor probe(doc);
        probe.setPosition(match.start + 1);
        const QTextCharFormat format = probe.charFormat();

        QTextCursor cursor(doc);
        cursor.setPosition(match.start);
        cursor.setPosition(match.start + match.length, QTextCursor::KeepAnchor);
        const QString text = expandReplacement(options.replacement, match.groups, options.regex);
        if (text.isEmpty())
            cursor.removeSelectedText();
        else
            cursor.insertText(text, format);
    }
    edit.endEditBlock();
}

int replaceAll(QTextDocument *doc, const SearchOptions &options)
{
    const QList<Match> matches = findAll(doc, pattern(options));
    replaceMatches(doc, matches, options);
    return matches.size();
}

QList<Hit> findInScenes(const QList<ChapterNode> &chapters, const QHash<QString, QString> &markdown,
                        const QHash<QString, QTextDocument *> &open, const QRegularExpression &re, int limit)
{
    QList<Hit> hits;
    if (!re.isValid() || re.pattern().isEmpty())
        return hits;
    forEachScene(chapters, markdown, open,
                 [&](const ChapterNode &chapter, const SceneNode &scene, QTextDocument *doc, bool) {
                     const QList<Match> matches = findAll(doc, re);
                     for (int i = 0; i < matches.size(); ++i) {
                         Hit hit = makeHit(doc, matches.at(i), i);
                         hit.sceneId = scene.id;
                         hit.chapterTitle = chapter.title;
                         hit.sceneTitle = scene.title;
                         hits.append(hit);
                         if (limit > 0 && hits.size() >= limit)
                             return false;
                     }
                     return true;
                 });
    return hits;
}

ReplaceReport replaceInScenes(const QList<ChapterNode> &chapters, QHash<QString, QString> *markdown,
                              const QHash<QString, QTextDocument *> &open, const SearchOptions &options,
                              const std::function<void(const QString &sceneId)> &beforeChange)
{
    ReplaceReport report;
    const QRegularExpression re = pattern(options);
    if (!re.isValid() || re.pattern().isEmpty())
        return report;
    forEachScene(chapters, *markdown, open,
                 [&](const ChapterNode &, const SceneNode &scene, QTextDocument *doc, bool scratch) {
                     const QList<Match> matches = findAll(doc, re);
                     if (matches.isEmpty())
                         return true;
                     if (beforeChange)
                         beforeChange(scene.id);
                     replaceMatches(doc, matches, options);
                     if (scratch) {
                         bool simplified = false;
                         markdown->insert(scene.id, MarkdownIO::toMarkdown(doc, &simplified));
                         if (simplified)
                             ++report.simplified;
                     }
                     report.matches += matches.size();
                     ++report.scenes;
                     report.sceneIds << scene.id;
                     return true;
                 });
    return report;
}

}  // namespace Search
