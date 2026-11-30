// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "markdownio.h"

#include <QDebug>
#include <QFont>
#include <QList>
#include <QRegularExpression>
#include <QStringList>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFormat>
#include <QTextFragment>

namespace MarkdownIO {
namespace {

const QChar kNbsp(0x00A0);
const QChar kLineSep = QChar::LineSeparator;

struct Run {
    QString text;
    bool bold = false;
    bool italic = false;
};
using Line = QList<Run>;

bool isHorizontalRule(const QTextBlock &block)
{
    return block.text().isEmpty()
        && block.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
}

bool isAlnum(QChar c)
{
    return c.isLetterOrNumber();
}

// True when text[i] starts a character reference such as &amp; or &#35;.
bool entityAt(const QString &text, int i)
{
    static const QRegularExpression entity(
        QStringLiteral("&(?:#[0-9]{1,7}|#[xX][0-9a-fA-F]{1,6}|[A-Za-z][A-Za-z0-9]{1,31});"));
    return entity.match(text, i, QRegularExpression::NormalMatch,
                        QRegularExpression::AnchorAtOffsetMatchOption)
        .hasMatch();
}

// Escapes characters that carry meaning anywhere inside a line.
QString escapeInline(const QString &text)
{
    QString out;
    out.reserve(text.size() + 8);
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        switch (c.unicode()) {
        case '\\':
        case '`':
        case '*':
        case '[':
        case ']':
        case '<':
        case '~':
            out += QLatin1Char('\\');
            out += c;
            break;
        case '_': {
            // Between two letters or digits an underscore is plain text.
            const bool intraword = i > 0 && i + 1 < text.size() && isAlnum(text.at(i - 1))
                && isAlnum(text.at(i + 1));
            if (!intraword)
                out += QLatin1Char('\\');
            out += c;
            break;
        }
        case '&':
            if (entityAt(text, i))
                out += QLatin1Char('\\');
            out += c;
            break;
        default:
            out += c;
        }
    }
    return out;
}

// Escapes constructs that only matter at the start of a line: headings, quotes,
// bullets, numbered lists, thematic breaks, and setext underlines.
QString escapeLineStart(const QString &line)
{
    static const QRegularExpression ordered(QStringLiteral("^[0-9]{1,9}([.)])(?:[ \\t]|$)"));
    static const QRegularExpression dashOnly(QStringLiteral("^-[- \\t]*$"));
    static const QRegularExpression equalsOnly(QStringLiteral("^=+[ \\t]*$"));

    if (line.isEmpty())
        return line;
    const QChar first = line.at(0);
    const QChar second = line.size() > 1 ? line.at(1) : QChar();

    if (first == QLatin1Char('#')) {
        int count = 0;
        while (count < line.size() && line.at(count) == QLatin1Char('#'))
            ++count;
        const bool endsMarker = count == line.size() || line.at(count) == QLatin1Char(' ')
            || line.at(count) == QLatin1Char('\t');
        return (count <= 6 && endsMarker) ? QLatin1Char('\\') + line : line;
    }
    if (first == QLatin1Char('>'))
        return QLatin1Char('\\') + line;
    if (first == QLatin1Char('-') || first == QLatin1Char('+')) {
        const bool bullet = line.size() == 1 || second == QLatin1Char(' ') || second == QLatin1Char('\t');
        if (bullet || (first == QLatin1Char('-') && dashOnly.match(line).hasMatch()))
            return QLatin1Char('\\') + line;
        return line;
    }
    if (first == QLatin1Char('=') && equalsOnly.match(line).hasMatch())
        return QLatin1Char('\\') + line;
    const QRegularExpressionMatch m = ordered.match(line);
    if (m.hasMatch()) {
        QString copy = line;
        copy.insert(m.capturedStart(1), QLatin1Char('\\'));
        return copy;
    }
    return line;
}

// Markdown strips leading spaces, and four of them would start a code block.
// Leading whitespace becomes no-break spaces, which stay visible and stay put.
// Trailing whitespace carries no meaning and is removed.
QString normalizeLine(QString line)
{
    int i = 0;
    QString lead;
    while (i < line.size() && (line.at(i) == QLatin1Char(' ') || line.at(i) == QLatin1Char('\t'))) {
        lead += line.at(i) == QLatin1Char('\t') ? QString(4, kNbsp) : QString(kNbsp);
        ++i;
    }
    line = lead + line.mid(i);
    while (!line.isEmpty() && (line.back() == QLatin1Char(' ') || line.back() == QLatin1Char('\t')))
        line.chop(1);
    return line;
}

QList<Line> linesOf(const QTextBlock &block, bool heading)
{
    QList<Line> lines(1);
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment fragment = it.fragment();
        if (!fragment.isValid())
            continue;
        const QTextCharFormat format = fragment.charFormat();
        Run run;
        run.bold = !heading && format.fontWeight() >= QFont::DemiBold;
        run.italic = format.fontItalic();
        QString text = fragment.text();
        text.remove(QChar::ObjectReplacementCharacter);

        const QStringList pieces = text.split(kLineSep);
        for (int i = 0; i < pieces.size(); ++i) {
            if (i > 0)
                lines.append(Line());
            if (pieces.at(i).isEmpty())
                continue;
            Run piece = run;
            piece.text = pieces.at(i);
            Line &line = lines.last();
            if (!line.isEmpty() && line.last().bold == piece.bold && line.last().italic == piece.italic)
                line.last().text += piece.text;
            else
                line.append(piece);
        }
    }
    return lines;
}

bool lineIsBlank(const Line &line)
{
    for (const Run &run : line)
        if (!run.text.trimmed().isEmpty())
            return false;
    return true;
}

// afterBreak and beforeBreak tell whether a hard line break touches the start or
// end of this line. The parser sees a break as a line separator character, which
// it treats like a letter, so emphasis next to it needs asterisks.
QString renderLine(const Line &line, bool emphasis, bool afterBreak, bool beforeBreak)
{
    // Only runs that actually get markers count as emphasis.
    auto emphasized = [&](const Run &run) {
        return emphasis && (run.bold || run.italic) && !run.text.trimmed().isEmpty();
    };

    QString out;
    QChar lastClose;  // closing delimiter of the previous run, when it ends exactly where this run starts
    for (int index = 0; index < line.size(); ++index) {
        const Run &run = line.at(index);
        if (!emphasized(run)) {
            out += escapeInline(run.text);
            lastClose = QChar();
            continue;
        }

        // Emphasis markers must hug the words, so whitespace moves outside them.
        int lead = 0;
        int trail = 0;
        while (lead < run.text.size() && run.text.at(lead).isSpace())
            ++lead;
        while (trail < run.text.size() - lead && run.text.at(run.text.size() - 1 - trail).isSpace())
            ++trail;
        const QString before = run.text.left(lead);
        const QString core = run.text.mid(lead, run.text.size() - lead - trail);
        const QString after = run.text.right(trail);

        // The characters right outside the markers decide which delimiters work.
        // A neighboring run with markers contributes a delimiter, not a letter.
        const bool wordBefore = lead > 0                          ? false
            : index == 0                                          ? afterBreak
            : emphasized(line.at(index - 1))                      ? false
                                                                  : isAlnum(line.at(index - 1).text.back());
        const bool wordAfter = trail > 0                          ? false
            : index + 1 >= line.size()                            ? beforeBreak
            : emphasized(line.at(index + 1))                      ? false
                                                                  : isAlnum(line.at(index + 1).text.front());
        const bool touching = lead == 0 && !lastClose.isNull();

        // Underscores read best, but they cannot open or close inside a word.
        QString boldDelimiter = QStringLiteral("**");
        QChar italicDelimiter = (wordBefore || wordAfter) ? QLatin1Char('*') : QLatin1Char('_');
        // Two touching runs must not put the same character side by side: newer
        // parsers read "__" and "***" differently from the intended pairs.
        if (touching && run.italic && lastClose == italicDelimiter && italicDelimiter == QLatin1Char('_'))
            italicDelimiter = QLatin1Char('*');
        if (touching && !run.italic && lastClose == QLatin1Char('*') && !wordBefore && !wordAfter)
            boldDelimiter = QStringLiteral("__");

        QString body = escapeInline(core);
        if (run.bold)
            body = boldDelimiter + body + boldDelimiter;
        if (run.italic)
            body = QString(italicDelimiter) + body + QString(italicDelimiter);
        out += before + body + after;
        lastClose = trail == 0 ? (run.italic ? italicDelimiter : boldDelimiter.back()) : QChar();
    }
    return out;
}

// The text of one block as it survives a save and reload, or an empty string
// when the block is dropped (empty paragraphs cannot be stored).
QString storedBlockText(const QTextBlock &block)
{
    if (isHorizontalRule(block))
        return QStringLiteral("\x01HR");
    const bool heading = block.blockFormat().headingLevel() > 0;
    QStringList pieces = block.text().split(kLineSep);
    for (QString &piece : pieces)
        piece = piece.trimmed();
    while (!pieces.isEmpty() && pieces.first().isEmpty())
        pieces.removeFirst();
    while (!pieces.isEmpty() && pieces.last().isEmpty())
        pieces.removeLast();
    return pieces.join(heading ? QString(QLatin1Char(' ')) : QString(kLineSep));
}

// Renders one block as Markdown. Returns an empty string for a block with
// nothing to store.
QString renderBlock(const QTextBlock &block, bool emphasis)
{
    if (isHorizontalRule(block))
        return QStringLiteral("* * *");

    const int level = block.blockFormat().headingLevel();
    QList<Line> lines = linesOf(block, level > 0);
    while (!lines.isEmpty() && lineIsBlank(lines.first()))
        lines.removeFirst();
    while (!lines.isEmpty() && lineIsBlank(lines.last()))
        lines.removeLast();
    if (lines.isEmpty())
        return QString();

    QStringList rendered;
    for (int i = 0; i < lines.size(); ++i) {
        QString text = normalizeLine(renderLine(lines.at(i), emphasis, i > 0, i + 1 < lines.size()));
        if (level == 0)
            text = escapeLineStart(text);
        rendered << text;
    }
    if (level > 0)
        return QString(qBound(1, level, 6), QLatin1Char('#')) + QLatin1Char(' ')
            + rendered.join(QLatin1Char(' '));
    return rendered.join(QStringLiteral("\\\n"));  // a backslash ends a line with a hard break
}

QString joinBlocks(const QStringList &blocks)
{
    return blocks.isEmpty() ? QString() : blocks.join(QStringLiteral("\n\n")) + QLatin1Char('\n');
}

QString renderAll(const QTextDocument *doc, bool emphasis)
{
    QStringList blocks;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const QString text = renderBlock(block, emphasis);
        if (!text.isEmpty())
            blocks << text;
    }
    return joinBlocks(blocks);
}

}  // namespace

void fromMarkdown(QTextDocument *doc, const QString &markdown)
{
    // Qt reads a hard line break as a new paragraph, which would turn every
    // Shift+Enter into a paragraph break after a reload. A backslash directly
    // before a line ending, when it is not itself escaped and more text follows
    // in the paragraph, becomes a line separator before parsing.
    static const QRegularExpression hardBreak(
        QString::fromLatin1(R"re((?<!\\)((?:\\\\)*)\\\n[ \t]*(?=[^ \t\n]))re"));
    QString source = markdown;
    source.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    source.replace(hardBreak, QStringLiteral("\\1") + QString(kLineSep));
    doc->setMarkdown(source, QTextDocument::MarkdownDialectCommonMark);
}

QString escapeText(const QString &text)
{
    QString line = escapeInline(text.simplified());
    // A trailing run of # would be read as the optional closing sequence of a heading.
    if (line.endsWith(QLatin1Char('#')))
        line.insert(line.size() - 1, QLatin1Char('\\'));
    return line;
}

QString storedPlainText(const QTextDocument *doc)
{
    QStringList blocks;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const QString text = storedBlockText(block);
        if (!text.isEmpty())
            blocks << text;
    }
    return blocks.join(QLatin1Char('\n'));
}

QString toMarkdown(const QTextDocument *doc, bool *simplified)
{
    if (simplified)
        *simplified = false;

    // Each paragraph is written with bold and italic and checked on its own. A
    // paragraph whose emphasis the parser reads differently (for example italic
    // that starts in the middle of a word, next to punctuation) is written as
    // plain text, so one awkward paragraph does not cost the rest of the scene
    // its formatting. The words are never changed.
    QStringList blocks;
    bool anyPlain = false;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        QString text = renderBlock(block, true);
        if (text.isEmpty())
            continue;
        const QString plain = renderBlock(block, false);
        if (text != plain) {
            QTextDocument check;
            fromMarkdown(&check, text);
            if (storedPlainText(&check) != storedBlockText(block)) {
                text = plain;
                anyPlain = true;
            }
        }
        blocks << text;
    }
    if (simplified)
        *simplified = anyPlain;

    // Last line of defense: the whole scene must read back unchanged.
    const QString markdown = joinBlocks(blocks);
    const QString expected = storedPlainText(doc);
    {
        QTextDocument check;
        fromMarkdown(&check, markdown);
        if (storedPlainText(&check) == expected)
            return markdown;
    }

    if (simplified)
        *simplified = true;
    const QString fallback = renderAll(doc, false);
    {
        QTextDocument check;
        fromMarkdown(&check, fallback);
        if (storedPlainText(&check) != expected)
            qWarning() << "MarkdownIO: a scene does not survive serialization; this is a bug";
    }
    return fallback;
}

}  // namespace MarkdownIO
