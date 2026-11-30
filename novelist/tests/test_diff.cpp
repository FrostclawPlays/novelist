// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include <QRandomGenerator>
#include <QtTest>

#include "diff.h"

using Diff::Op;

class TestDiff : public QObject {
    Q_OBJECT

private slots:
    void identicalTextsHaveNoChanges();
    void emptyTexts();
    void tokensSeparateWordsSpacesAndPunctuation();
    void editScriptIsShortestOnRandomInput();
    void editScriptGivesUpOnHugeDifferences();
    void replacedWordIsShownAsDeleteThenInsert();
    void addedAndRemovedWords();
    void punctuationChangesStayTiny();
    void rewrittenSentenceIsOneBlock();
    void unchangedParagraphsAreNotTouched();
    void paragraphSplitAndMerge();
    void trailingNewlineDifference();
    void piecesAlwaysRebuildBothTexts();
    void largeSceneWithFewEdits();
    void completelyRewrittenLargeSceneStillRebuilds();
};

namespace {

QString kinds(const Diff::Result &r)
{
    QString out;
    for (const Diff::Piece &p : r.pieces) {
        out += p.op == Op::Equal ? QLatin1Char('=') : p.op == Op::Delete ? QLatin1Char('-') : QLatin1Char('+');
        out += QLatin1Char('[') + p.text + QLatin1Char(']');
    }
    return out;
}

// Independent reference: the classic quadratic table, with no relation to the code under test.
int lcsLength(const QList<int> &a, const QList<int> &b)
{
    QList<QList<int>> t(a.size() + 1, QList<int>(b.size() + 1, 0));
    for (int i = 1; i <= a.size(); ++i) {
        for (int j = 1; j <= b.size(); ++j) {
            t[i][j] = a[i - 1] == b[j - 1] ? t[i - 1][j - 1] + 1 : std::max(t[i - 1][j], t[i][j - 1]);
        }
    }
    return t[a.size()][b.size()];
}

}  // namespace

void TestDiff::identicalTextsHaveNoChanges()
{
    const QString text = QStringLiteral("The train left.\n\nAnother train came.\n");
    const Diff::Result r = Diff::compare(text, text);
    QVERIFY(r.identical());
    QCOMPARE(r.changes, 0);
    QCOMPARE(r.wordsAdded, 0);
    QCOMPARE(r.wordsRemoved, 0);
    QCOMPARE(r.pieces.size(), 1);
    QCOMPARE(r.pieces.first().op, Op::Equal);
    QCOMPARE(r.pieces.first().text, text);
    QVERIFY(!r.approximate);
}

void TestDiff::emptyTexts()
{
    QVERIFY(Diff::compare(QString(), QString()).identical());
    QVERIFY(Diff::compare(QString(), QString()).pieces.isEmpty());

    const Diff::Result added = Diff::compare(QString(), QStringLiteral("Hello there."));
    QCOMPARE(kinds(added), QStringLiteral("+[Hello there.]"));
    QCOMPARE(added.wordsAdded, 2);
    QCOMPARE(added.wordsRemoved, 0);
    QCOMPARE(added.changes, 1);

    const Diff::Result removed = Diff::compare(QStringLiteral("Hello there."), QString());
    QCOMPARE(kinds(removed), QStringLiteral("-[Hello there.]"));
    QCOMPARE(removed.wordsRemoved, 2);
}

void TestDiff::tokensSeparateWordsSpacesAndPunctuation()
{
    QCOMPARE(Diff::tokens(QStringLiteral("Don't stop.")),
             (QStringList{QStringLiteral("Don't"), QStringLiteral(" "), QStringLiteral("stop"), QStringLiteral(".")}));
    QCOMPARE(Diff::tokens(QStringLiteral("well-known")), (QStringList{QStringLiteral("well-known")}));
    QCOMPARE(Diff::tokens(QStringLiteral("it’s")), (QStringList{QStringLiteral("it’s")}));
    QCOMPARE(Diff::tokens(QStringLiteral("end- 'x'")),
             (QStringList{QStringLiteral("end"), QStringLiteral("-"), QStringLiteral(" "), QStringLiteral("'"),
                          QStringLiteral("x"), QStringLiteral("'")}));
    QCOMPARE(Diff::tokens(QStringLiteral("a  b\n\nc")),
             (QStringList{QStringLiteral("a"), QStringLiteral("  "), QStringLiteral("b"), QStringLiteral("\n"),
                          QStringLiteral("\n"), QStringLiteral("c")}));
    QCOMPARE(Diff::tokens(QStringLiteral("a—b")),
             (QStringList{QStringLiteral("a"), QStringLiteral("—"), QStringLiteral("b")}));
    QCOMPARE(Diff::tokens(QStringLiteral("é")).size(), 1);
    QCOMPARE(Diff::tokens(QStringLiteral("🚂")).size(), 1);
}

void TestDiff::editScriptIsShortestOnRandomInput()
{
    QRandomGenerator rng(12345);
    for (int round = 0; round < 600; ++round) {
        const int alphabet = 2 + int(rng.bounded(5));
        QList<int> a, b;
        const int n = int(rng.bounded(40));
        const int m = int(rng.bounded(40));
        for (int i = 0; i < n; ++i)
            a << int(rng.bounded(alphabet));
        for (int i = 0; i < m; ++i)
            b << int(rng.bounded(alphabet));

        bool exact = false;
        const QList<Op> script = Diff::editScript(a, b, &exact);
        QVERIFY(exact);

        QList<int> fromA, rebuilt;
        int i = 0, j = 0, equal = 0;
        for (const Op op : script) {
            if (op == Op::Equal) {
                QVERIFY2(a.at(i) == b.at(j), "Equal must pair identical elements");
                rebuilt << a.at(i);
                ++i;
                ++j;
                ++equal;
            } else if (op == Op::Delete) {
                ++i;
            } else {
                rebuilt << b.at(j);
                ++j;
            }
        }
        QCOMPARE(i, n);
        QCOMPARE(j, m);
        QCOMPARE(rebuilt, b);
        // Shortest means the most elements kept: the longest common subsequence.
        QCOMPARE(equal, lcsLength(a, b));
    }
}

void TestDiff::editScriptGivesUpOnHugeDifferences()
{
    QList<int> a, b;
    for (int i = 0; i < 500; ++i) {
        a << i;
        b << 1000 + i;
    }
    bool exact = true;
    const QList<Op> script = Diff::editScript(a, b, &exact, 100);
    QVERIFY(!exact);
    QCOMPARE(script.size(), 1000);
    QCOMPARE(script.count(Op::Delete), 500);
    QCOMPARE(script.count(Op::Insert), 500);
    QCOMPARE(script.count(Op::Equal), 0);

    a.prepend(-1);
    b.prepend(-1);
    a.append(-2);
    b.append(-2);
    const QList<Op> kept = Diff::editScript(a, b, &exact, 100);
    QVERIFY(!exact);
    QCOMPARE(kept.first(), Op::Equal);
    QCOMPARE(kept.last(), Op::Equal);
    QCOMPARE(kept.count(Op::Equal), 2);
}

void TestDiff::replacedWordIsShownAsDeleteThenInsert()
{
    const Diff::Result r = Diff::compare(QStringLiteral("The train left."), QStringLiteral("The tram left."));
    QCOMPARE(kinds(r), QStringLiteral("=[The ]-[train]+[tram]=[ left.]"));
    QCOMPARE(r.changes, 1);
    QCOMPARE(r.wordsRemoved, 1);
    QCOMPARE(r.wordsAdded, 1);
}

void TestDiff::addedAndRemovedWords()
{
    const Diff::Result added = Diff::compare(QStringLiteral("She ran home."), QStringLiteral("She ran all the way home."));
    QCOMPARE(kinds(added), QStringLiteral("=[She ran ]+[all the way ]=[home.]"));
    QCOMPARE(added.wordsAdded, 3);
    QCOMPARE(added.wordsRemoved, 0);

    const Diff::Result removed = Diff::compare(QStringLiteral("She ran all the way home."), QStringLiteral("She ran home."));
    QCOMPARE(kinds(removed), QStringLiteral("=[She ran ]-[all the way ]=[home.]"));
    QCOMPARE(removed.wordsRemoved, 3);
}

void TestDiff::punctuationChangesStayTiny()
{
    const Diff::Result r = Diff::compare(QStringLiteral("Wait, what? Nothing."), QStringLiteral("Wait. What? Nothing."));
    // The comma became a full stop and the next word got a capital. The one space between the
    // two edits joins them into a single change; everything around them is untouched.
    QCOMPARE(kinds(r), QStringLiteral("=[Wait]-[, what]+[. What]=[? Nothing.]"));
    QCOMPARE(r.changes, 1);
    QCOMPARE(r.wordsRemoved, 1);
    QCOMPARE(r.wordsAdded, 1);

    const Diff::Result apart = Diff::compare(QStringLiteral("Wait, what is this? Nothing."),
                                             QStringLiteral("Wait. What is this? Nothing!"));
    QCOMPARE(apart.changes, 2);
    QVERIFY(Diff::beforeText(r) == QStringLiteral("Wait, what? Nothing."));
    QVERIFY(Diff::afterText(r) == QStringLiteral("Wait. What? Nothing."));
}

void TestDiff::rewrittenSentenceIsOneBlock()
{
    const QString before = QStringLiteral("He walked slowly home.");
    const QString after = QStringLiteral("She ran quickly to the house.");
    const Diff::Result r = Diff::compare(before, after);
    QCOMPARE(r.changes, 1);
    QCOMPARE(kinds(r), QStringLiteral("-[He walked slowly home]+[She ran quickly to the house]=[.]"));
    QCOMPARE(Diff::beforeText(r), before);
    QCOMPARE(Diff::afterText(r), after);
}

void TestDiff::unchangedParagraphsAreNotTouched()
{
    const QString before = QStringLiteral("One.\nTwo.\nThree.\n");
    const QString after = QStringLiteral("One.\nTwo changed.\nThree.\n");
    const Diff::Result r = Diff::compare(before, after);
    QCOMPARE(r.changes, 1);
    QCOMPARE(kinds(r), QStringLiteral("=[One.\nTwo]+[ changed]=[.\nThree.\n]"));

    const Diff::Result inserted = Diff::compare(QStringLiteral("One.\nThree.\n"), QStringLiteral("One.\nTwo.\nThree.\n"));
    QCOMPARE(kinds(inserted), QStringLiteral("=[One.\n]+[Two.\n]=[Three.\n]"));

    const Diff::Result cut = Diff::compare(QStringLiteral("One.\nTwo.\n"), QStringLiteral("One.\n"));
    QCOMPARE(kinds(cut), QStringLiteral("=[One.\n]-[Two.\n]"));
}

void TestDiff::paragraphSplitAndMerge()
{
    const Diff::Result split = Diff::compare(QStringLiteral("One sentence. Another sentence.\n"),
                                             QStringLiteral("One sentence.\nAnother sentence.\n"));
    QCOMPARE(split.changes, 1);
    QCOMPARE(split.wordsAdded, 0);
    QCOMPARE(split.wordsRemoved, 0);
    QVERIFY(Diff::afterText(split) == QStringLiteral("One sentence.\nAnother sentence.\n"));
    QVERIFY(Diff::beforeText(split) == QStringLiteral("One sentence. Another sentence.\n"));
    QCOMPARE(kinds(split), QStringLiteral("=[One sentence.]-[ ]+[\n]=[Another sentence.\n]"));

    const Diff::Result merge = Diff::compare(QStringLiteral("One sentence.\nAnother sentence.\n"),
                                             QStringLiteral("One sentence. Another sentence.\n"));
    QCOMPARE(kinds(merge), QStringLiteral("=[One sentence.]-[\n]+[ ]=[Another sentence.\n]"));
}

void TestDiff::trailingNewlineDifference()
{
    const Diff::Result r = Diff::compare(QStringLiteral("Same words"), QStringLiteral("Same words\n"));
    QCOMPARE(kinds(r), QStringLiteral("=[Same words]+[\n]"));
    QCOMPARE(r.wordsAdded, 0);
    QCOMPARE(r.changes, 1);
}

void TestDiff::piecesAlwaysRebuildBothTexts()
{
    const QStringList words = {QStringLiteral("the"), QStringLiteral("train"), QStringLiteral("left"),
                               QStringLiteral("early,"), QStringLiteral("and"), QStringLiteral("\n"),
                               QStringLiteral("\n\n"), QStringLiteral("—"), QStringLiteral("“Wait!”"),
                               QStringLiteral("she"), QStringLiteral("said."), QStringLiteral("café"),
                               QStringLiteral("  "), QStringLiteral("🚂")};
    QRandomGenerator rng(777);
    auto randomText = [&](int length) {
        QString text;
        for (int i = 0; i < length; ++i) {
            text += words.at(int(rng.bounded(words.size())));
            if (rng.bounded(3) != 0)
                text += QLatin1Char(' ');
        }
        return text;
    };
    for (int round = 0; round < 400; ++round) {
        const QString before = randomText(int(rng.bounded(60)));
        QString after = before;
        // Most rounds edit the text a little, a few compare unrelated texts.
        if (rng.bounded(5) == 0) {
            after = randomText(int(rng.bounded(60)));
        } else {
            for (int edit = int(rng.bounded(6)); edit > 0 && !after.isEmpty(); --edit) {
                const int at = int(rng.bounded(after.size()));
                const int len = int(rng.bounded(12));
                after.replace(at, len, rng.bounded(2) ? randomText(int(rng.bounded(5))) : QString());
            }
        }
        const Diff::Result r = Diff::compare(before, after);
        QCOMPARE(Diff::beforeText(r), before);
        QCOMPARE(Diff::afterText(r), after);
        QCOMPARE(r.identical(), before == after);
        QVERIFY(!r.approximate);
        // No empty pieces, and no two neighbours of the same kind (Delete may precede Insert).
        for (int i = 0; i < r.pieces.size(); ++i) {
            QVERIFY(!r.pieces.at(i).text.isEmpty());
            if (i > 0)
                QVERIFY2(r.pieces.at(i).op != r.pieces.at(i - 1).op, qPrintable(kinds(r)));
            if (r.pieces.at(i).op == Op::Insert && i > 0)
                QVERIFY(r.pieces.at(i - 1).op != Op::Insert);
            if (r.pieces.at(i).op == Op::Delete && i > 0)
                QVERIFY2(r.pieces.at(i - 1).op == Op::Equal, qPrintable(kinds(r)));
        }
        int stretches = 0;
        for (int i = 0; i < r.pieces.size(); ++i) {
            if (r.pieces.at(i).op != Op::Equal && (i == 0 || r.pieces.at(i - 1).op == Op::Equal))
                ++stretches;
        }
        QCOMPARE(r.changes, stretches);
        int removed = 0, added = 0;
        for (const Diff::Piece &p : r.pieces) {
            if (p.op == Op::Delete)
                removed += Diff::wordCount(p.text);
            else if (p.op == Op::Insert)
                added += Diff::wordCount(p.text);
        }
        QCOMPARE(r.wordsRemoved, removed);
        QCOMPARE(r.wordsAdded, added);
    }
}

void TestDiff::largeSceneWithFewEdits()
{
    QString before;
    for (int p = 0; p < 400; ++p) {
        for (int s = 0; s < 8; ++s)
            before += QStringLiteral("Sentence %1 of paragraph %2 goes on for a while, as sentences do. ").arg(s).arg(p);
        before += QLatin1Char('\n');
    }
    QString after = before;
    after.replace(QStringLiteral("Sentence 3 of paragraph 100 "), QStringLiteral("A very different sentence about paragraph 100 "));
    after.replace(QStringLiteral("Sentence 4 of paragraph 250 goes"), QStringLiteral("Sentence 4 of paragraph 250 never goes"));
    after.remove(QStringLiteral("Sentence 0 of paragraph 399 goes on for a while, as sentences do. "));

    const Diff::Result r = Diff::compare(before, after);
    QVERIFY(!r.approximate);
    QCOMPARE(r.changes, 3);
    QCOMPARE(Diff::beforeText(r), before);
    QCOMPARE(Diff::afterText(r), after);
}

void TestDiff::completelyRewrittenLargeSceneStillRebuilds()
{
    QString before, after;
    for (int i = 0; i < 6000; ++i) {
        before += QStringLiteral("old%1 ").arg(i);
        after += QStringLiteral("new%1 ").arg(i);
    }
    const Diff::Result r = Diff::compare(before, after);
    QCOMPARE(Diff::beforeText(r), before);
    QCOMPARE(Diff::afterText(r), after);
    QVERIFY(r.approximate);  // too different to compare word by word
    QCOMPARE(r.changes, 1);
    QCOMPARE(r.wordsRemoved, 6000);
    QCOMPARE(r.wordsAdded, 6000);
}

QTEST_APPLESS_MAIN(TestDiff)
#include "test_diff.moc"
