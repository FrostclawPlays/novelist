// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include <QtTest>

#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>

#include "markdownio.h"
#include "search.h"

namespace {

SearchOptions opts(const QString &query, const QString &replacement = QString(), bool matchCase = false,
                   bool wholeWords = false, bool regex = false)
{
    SearchOptions o;
    o.query = query;
    o.replacement = replacement;
    o.matchCase = matchCase;
    o.wholeWords = wholeWords;
    o.regex = regex;
    return o;
}

int matchCount(const QString &text, const SearchOptions &options)
{
    QTextDocument doc;
    doc.setPlainText(text);
    return Search::findAll(&doc, Search::pattern(options)).size();
}

// "plain text|bold|italic" runs of the first paragraph, to compare formatting.
QString runs(const QTextDocument &doc)
{
    QStringList parts;
    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next()) {
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid())
                continue;
            QString tag;
            if (f.charFormat().fontWeight() > QFont::Normal)
                tag += QLatin1Char('B');
            if (f.charFormat().fontItalic())
                tag += QLatin1Char('I');
            parts << (tag.isEmpty() ? f.text() : QStringLiteral("[%1:%2]").arg(tag, f.text()));
        }
        parts << QStringLiteral("¶");
    }
    return parts.join(QString());
}

}  // namespace

class TestSearch : public QObject {
    Q_OBJECT

private slots:
    void plainQueriesAreLiteral();
    void caseSensitivity();
    void wholeWordsAndApostrophes();
    void curlyQuotesMatchStraightOnes();
    void regexAndErrors();
    void matchesStayInsideParagraphs();
    void findFromWalksBothWays();
    void replacementKeepsFormatting();
    void replaceAllIsOneUndoStep();
    void regexReplacementGroups();
    void emptyMatchesAreIgnored();
    void searchesAcrossScenes();
    void replacesAcrossScenes();
    void replacementsAreEscapedOnSave();
};

void TestSearch::plainQueriesAreLiteral()
{
    QCOMPARE(matchCount(QStringLiteral("a.c abc a.c"), opts(QStringLiteral("a.c"))), 2);
    QCOMPARE(matchCount(QStringLiteral("(x) [y] *z* $5 ^up \\n"), opts(QStringLiteral("(x)"))), 1);
    QCOMPARE(matchCount(QStringLiteral("(x) [y] *z* $5 ^up \\n"), opts(QStringLiteral("*z*"))), 1);
    QCOMPARE(matchCount(QStringLiteral("(x) [y] *z* $5 ^up \\n"), opts(QStringLiteral("$5"))), 1);
    QCOMPARE(matchCount(QStringLiteral("(x) [y] *z* $5 ^up \\n"), opts(QStringLiteral("\\n"))), 1);
    QCOMPARE(matchCount(QStringLiteral("café Café"), opts(QStringLiteral("café"))), 2);
    QCOMPARE(matchCount(QStringLiteral("anything"), opts(QString())), 0);
}

void TestSearch::caseSensitivity()
{
    QCOMPARE(matchCount(QStringLiteral("Dark dark DARK"), opts(QStringLiteral("dark"))), 3);
    QCOMPARE(matchCount(QStringLiteral("Dark dark DARK"), opts(QStringLiteral("dark"), QString(), true)), 1);
    QCOMPARE(matchCount(QStringLiteral("Über über"), opts(QStringLiteral("über"))), 2);  // non-ASCII folds too
}

void TestSearch::wholeWordsAndApostrophes()
{
    const auto whole = [](const QString &text, const QString &query) {
        return matchCount(text, opts(query, QString(), false, true));
    };
    QCOMPARE(whole(QStringLiteral("he hello the he's she"), QStringLiteral("he")), 1);  // not "he's", not "the"
    QCOMPARE(whole(QStringLiteral("don't don"), QStringLiteral("don")), 1);              // only the bare word
    QCOMPARE(whole(QStringLiteral("o'clock clock"), QStringLiteral("clock")), 1);
    QCOMPARE(whole(QStringLiteral("don't"), QStringLiteral("don't")), 1);
    QCOMPARE(whole(QStringLiteral("Ünder über"), QStringLiteral("über")), 1);
    QCOMPARE(whole(QStringLiteral("ab1 ab 1ab"), QStringLiteral("ab")), 1);              // digits join words
    QCOMPARE(whole(QStringLiteral("(he) \"he,\" he."), QStringLiteral("he")), 3);       // punctuation does not
}

void TestSearch::curlyQuotesMatchStraightOnes()
{
    const QString text = QStringLiteral("She said “don’t” and he said \"don't\".");
    QCOMPARE(matchCount(text, opts(QStringLiteral("don't"))), 2);
    QCOMPARE(matchCount(text, opts(QStringLiteral("\"don't\""))), 2);  // straight quotes find curly pairs too
    QCOMPARE(matchCount(text, opts(QStringLiteral("“don’t”"))), 1);
    QCOMPARE(matchCount(text, opts(QStringLiteral("said \"don"))), 2);
    QCOMPARE(matchCount(text, opts(QStringLiteral("don't"), QString(), false, false, true)), 1);
}

void TestSearch::regexAndErrors()
{
    QString error;
    QRegularExpression re = Search::pattern(opts(QStringLiteral("(unclosed"), QString(), false, false, true), &error);
    QVERIFY(!re.isValid());
    QVERIFY(!error.isEmpty());

    re = Search::pattern(opts(QString()), &error);
    QVERIFY(re.pattern().isEmpty());  // an empty query searches for nothing
    QVERIFY(error.isEmpty());         // and is not an error

    QCOMPARE(matchCount(QStringLiteral("one  two   three"), opts(QStringLiteral(" {2,}"), QString(), false, false, true)), 2);
    QCOMPARE(matchCount(QStringLiteral("colour color"), opts(QStringLiteral("colou?r"), QString(), false, false, true)), 2);
    QCOMPARE(matchCount(QStringLiteral("cat concat"), opts(QStringLiteral("cat"), QString(), false, true, true)), 1);
    QCOMPARE(matchCount(QStringLiteral("Ärger ärger"), opts(QStringLiteral("\\p{L}+"), QString(), false, false, true)), 2);
}

void TestSearch::matchesStayInsideParagraphs()
{
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("first end\nstart second\n\nthird"));
    QCOMPARE(Search::findAll(&doc, Search::pattern(opts(QStringLiteral("end start")))).size(), 0);
    QCOMPARE(Search::findAll(&doc, Search::pattern(opts(QStringLiteral("^\\w+"), QString(), false, false, true))).size(), 3);
    QCOMPARE(Search::findAll(&doc, Search::pattern(opts(QStringLiteral("\\w+$"), QString(), false, false, true))).size(), 3);

    const QList<Search::Match> matches = Search::findAll(&doc, Search::pattern(opts(QStringLiteral("second"))));
    QCOMPARE(matches.size(), 1);
    QCOMPARE(doc.toPlainText().mid(matches.at(0).start, matches.at(0).length), QStringLiteral("second"));
}

void TestSearch::findFromWalksBothWays()
{
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("aa bb aa bb aa"));
    const QRegularExpression re = Search::pattern(opts(QStringLiteral("aa")));
    Search::Match m;
    QVERIFY(Search::findFrom(&doc, re, 0, false, &m));
    QCOMPARE(m.start, 0);
    QVERIFY(Search::findFrom(&doc, re, 1, false, &m));
    QCOMPARE(m.start, 6);
    QVERIFY(Search::findFrom(&doc, re, 7, false, &m));
    QCOMPARE(m.start, 12);
    QVERIFY(!Search::findFrom(&doc, re, 13, false, &m));
    QVERIFY(Search::findFrom(&doc, re, 12, true, &m));
    QCOMPARE(m.start, 6);
    QVERIFY(Search::findFrom(&doc, re, 6, true, &m));
    QCOMPARE(m.start, 0);
    QVERIFY(!Search::findFrom(&doc, re, 0, true, &m));
}

void TestSearch::replacementKeepsFormatting()
{
    QTextDocument doc;
    MarkdownIO::fromMarkdown(&doc, QStringLiteral("The **dark** night, a *very dark* road, dark."));
    QCOMPARE(runs(doc), QStringLiteral("The [B:dark] night, a [I:very dark] road, dark.¶"));

    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("dark"), QStringLiteral("pale"))), 3);
    QCOMPARE(runs(doc), QStringLiteral("The [B:pale] night, a [I:very pale] road, pale.¶"));
    QCOMPARE(MarkdownIO::toMarkdown(&doc), QStringLiteral("The **pale** night, a _very pale_ road, pale.\n"));

    MarkdownIO::fromMarkdown(&doc, QStringLiteral("a b**c** d"));
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("b"), QStringLiteral("XY"))), 1);
    QCOMPARE(doc.toPlainText(), QStringLiteral("a XYc d"));

    MarkdownIO::fromMarkdown(&doc, QStringLiteral("very, very good"));
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("very, "), QString())), 1);
    QCOMPARE(doc.toPlainText(), QStringLiteral("very good"));
}

void TestSearch::replaceAllIsOneUndoStep()
{
    QTextDocument doc;
    MarkdownIO::fromMarkdown(&doc, QStringLiteral("one two one\n\ntwo one"));
    doc.setUndoRedoEnabled(true);
    doc.clearUndoRedoStacks();
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("one"), QStringLiteral("1"))), 3);
    QCOMPARE(doc.toPlainText(), QStringLiteral("1 two 1\ntwo 1"));
    doc.undo();
    QCOMPARE(doc.toPlainText(), QStringLiteral("one two one\ntwo one"));
    QVERIFY(!doc.isUndoAvailable());
    doc.redo();
    QCOMPARE(doc.toPlainText(), QStringLiteral("1 two 1\ntwo 1"));
}

void TestSearch::regexReplacementGroups()
{
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("Smith, John\nDoe, Jane"));
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("(\\w+), (\\w+)"), QStringLiteral("\\2 \\1"), false, false, true)), 2);
    QCOMPARE(doc.toPlainText(), QStringLiteral("John Smith\nJane Doe"));

    doc.setPlainText(QStringLiteral("a-b"));
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("-"), QStringLiteral("\\\\"), false, false, true)), 1);  // \\ is one backslash
    QCOMPARE(doc.toPlainText(), QStringLiteral("a\\b"));

    doc.setPlainText(QStringLiteral("x"));
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("x"), QStringLiteral("[\\0][\\5][\\n]"), false, false, true)), 1);
    QCOMPARE(doc.toPlainText(), QStringLiteral("[x][][\\n]"));  // a missing group is empty, other escapes stay

    doc.setPlainText(QStringLiteral("x"));
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("x"), QStringLiteral("\\1"))), 1);
    QCOMPARE(doc.toPlainText(), QStringLiteral("\\1"));

    doc.setPlainText(QStringLiteral("x"));
    Search::replaceAll(&doc, opts(QStringLiteral("x"), QStringLiteral("a\nb")));
    QCOMPARE(doc.blockCount(), 1);
    QCOMPARE(doc.toPlainText(), QStringLiteral("a b"));
}

void TestSearch::emptyMatchesAreIgnored()
{
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("abc"));
    QCOMPARE(Search::findAll(&doc, Search::pattern(opts(QStringLiteral("x*"), QString(), false, false, true))).size(), 0);
    QCOMPARE(Search::replaceAll(&doc, opts(QStringLiteral("x*"), QStringLiteral("-"), false, false, true)), 0);
    QCOMPARE(doc.toPlainText(), QStringLiteral("abc"));
}

namespace {

struct Manuscript {
    QList<ChapterNode> chapters;
    QHash<QString, QString> markdown;
};

Manuscript makeManuscript()
{
    Manuscript m;
    ChapterNode one;
    one.id = QStringLiteral("c1");
    one.title = QStringLiteral("Arrival");
    ChapterNode two;
    two.id = QStringLiteral("c2");
    two.title = QStringLiteral("Winter");
    const auto scene = [&](ChapterNode &chapter, const QString &id, const QString &title, const QString &text) {
        SceneNode s;
        s.id = id;
        s.title = title;
        chapter.scenes.append(s);
        m.markdown.insert(id, text);
    };
    scene(one, QStringLiteral("s1"), QStringLiteral("Station"), QStringLiteral("The train was *late*. The train left.\n\nNothing here.\n"));
    scene(one, QStringLiteral("s2"), QStringLiteral("Empty"), QString());
    scene(two, QStringLiteral("s3"), QStringLiteral("Snow"), QStringLiteral("No match here.\n"));
    scene(two, QStringLiteral("s4"), QStringLiteral("House"), QStringLiteral("A **train** whistle.\\\nThe train again.\n"));
    m.chapters = {one, two};
    return m;
}

}  // namespace

void TestSearch::searchesAcrossScenes()
{
    Manuscript m = makeManuscript();
    const QRegularExpression re = Search::pattern(opts(QStringLiteral("train")));

    QList<Search::Hit> hits = Search::findInScenes(m.chapters, m.markdown, {}, re);
    QCOMPARE(hits.size(), 4);
    QCOMPARE(hits.at(0).sceneId, QStringLiteral("s1"));
    QCOMPARE(hits.at(0).ordinal, 0);
    QCOMPARE(hits.at(1).ordinal, 1);
    QCOMPARE(hits.at(2).sceneId, QStringLiteral("s4"));
    QCOMPARE(hits.at(2).chapterTitle, QStringLiteral("Winter"));
    QCOMPARE(hits.at(2).sceneTitle, QStringLiteral("House"));
    QCOMPARE(hits.at(3).ordinal, 1);
    QCOMPARE(hits.at(0).text, QStringLiteral("train"));
    QCOMPARE(hits.at(0).before, QStringLiteral("The "));
    QCOMPARE(hits.at(0).after, QStringLiteral(" was late. The train left."));
    QCOMPARE(hits.at(3).before, QStringLiteral("A train whistle. The "));  // a hard break shows as a space

    // An open document wins over the stored text, even with unsaved edits.
    QTextDocument open;
    MarkdownIO::fromMarkdown(&open, QStringLiteral("train train train\n"));
    QHash<QString, QTextDocument *> openDocs;
    openDocs.insert(QStringLiteral("s3"), &open);
    hits = Search::findInScenes(m.chapters, m.markdown, openDocs, re);
    QCOMPARE(hits.size(), 7);
    QCOMPARE(hits.at(2).sceneId, QStringLiteral("s3"));

    QCOMPARE(Search::findInScenes(m.chapters, m.markdown, {}, re, 2).size(), 2);
    QCOMPARE(Search::findInScenes(m.chapters, m.markdown, {}, Search::pattern(opts(QStringLiteral("zebra")))).size(), 0);
}

void TestSearch::replacesAcrossScenes()
{
    Manuscript m = makeManuscript();
    QTextDocument open;
    MarkdownIO::fromMarkdown(&open, QStringLiteral("Open: train.\n"));
    QHash<QString, QTextDocument *> openDocs;
    openDocs.insert(QStringLiteral("s3"), &open);

    QStringList backedUp;
    const Search::ReplaceReport report = Search::replaceInScenes(
        m.chapters, &m.markdown, openDocs, opts(QStringLiteral("train"), QStringLiteral("tram")),
        [&](const QString &id) { backedUp << id; });
    QCOMPARE(report.matches, 5);
    QCOMPARE(report.scenes, 3);
    QCOMPARE(report.simplified, 0);
    QCOMPARE(report.sceneIds, (QStringList{QStringLiteral("s1"), QStringLiteral("s3"), QStringLiteral("s4")}));
    QCOMPARE(backedUp, report.sceneIds);

    QCOMPARE(m.markdown.value(QStringLiteral("s1")), QStringLiteral("The tram was _late_. The tram left.\n\nNothing here.\n"));
    QCOMPARE(m.markdown.value(QStringLiteral("s4")), QStringLiteral("A **tram** whistle.\\\nThe tram again.\n"));
    QCOMPARE(m.markdown.value(QStringLiteral("s2")), QString());
    QCOMPARE(m.markdown.value(QStringLiteral("s3")), QStringLiteral("No match here.\n"));  // the open document was edited instead
    QCOMPARE(open.toPlainText(), QStringLiteral("Open: tram."));

    backedUp.clear();
    const Search::ReplaceReport none = Search::replaceInScenes(
        m.chapters, &m.markdown, openDocs, opts(QStringLiteral("train"), QStringLiteral("x")),
        [&](const QString &id) { backedUp << id; });
    QCOMPARE(none.matches, 0);
    QVERIFY(backedUp.isEmpty());
}

void TestSearch::replacementsAreEscapedOnSave()
{
    Manuscript m = makeManuscript();
    const QString tricky = QStringLiteral("*stars* <b> 1. # [x]");
    const Search::ReplaceReport report = Search::replaceInScenes(
        m.chapters, &m.markdown, {}, opts(QStringLiteral("Nothing"), tricky));
    QCOMPARE(report.scenes, 1);

    QTextDocument doc;
    MarkdownIO::fromMarkdown(&doc, m.markdown.value(QStringLiteral("s1")));
    QVERIFY(doc.toPlainText().contains(tricky + QStringLiteral(" here.")));
}

QTEST_MAIN(TestSearch)
#include "test_search.moc"
