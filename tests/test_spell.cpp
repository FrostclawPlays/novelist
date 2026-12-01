// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include <QMenu>
#include <QSignalSpy>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QtTest>

#include "editorwidget.h"
#include "fakespell.h"
#include "spellchecker.h"
#include "spellhighlighter.h"

namespace {

QStringList wordTexts(const QString &text)
{
    QStringList words;
    for (const SpellChecker::Span &span : SpellChecker::words(text))
        words << text.mid(span.start, span.length);
    return words;
}

QStringList badWords(const SpellChecker &checker, const QString &text)
{
    QStringList words;
    for (const SpellChecker::Span &span : checker.misspellings(text))
        words << text.mid(span.start, span.length);
    return words;
}

// The ranges the highlighter underlined in the first block of a document.
QList<QPair<int, int>> underlined(const QTextDocument &doc, int blockNumber = 0)
{
    QList<QPair<int, int>> ranges;
    const QTextBlock block = doc.findBlockByNumber(blockNumber);
    for (const QTextLayout::FormatRange &range : block.layout()->formats()) {
        if (range.format.underlineStyle() == QTextCharFormat::SpellCheckUnderline)
            ranges.append({range.start, range.length});
    }
    return ranges;
}

}  // namespace

class TestSpell : public QObject {
    Q_OBJECT
private slots:
    void splitsTextIntoWords();
    void matchesLanguageTags();
    void flagsWordsThatAreNotInTheDictionary();
    void skipsNumbersAndSingleLetters();
    void inactiveCheckerFlagsNothing();
    void projectWordsAreAcceptedWithoutRegardToCase();
    void possessivesOfProjectWords();
    void ignoredWordsLastForTheSession();
    void removingProjectWords();
    void suggestionsKeepCurlyApostrophes();
    void languageChangeRechecksText();
    void highlighterUnderlinesWithoutEditing();
    void highlighterFollowsTheChecker();
    void contextMenuOffersCorrections();
    void correctionKeepsFormatting();
    void systemEndToEnd();
};

void TestSpell::splitsTextIntoWords()
{
    QCOMPARE(wordTexts(QStringLiteral("Don't stop—it's a well-known thing, O’Brien said.")),
             (QStringList{"Don't", "stop", "it's", "a", "well", "known", "thing", QStringLiteral("O’Brien"), "said"}));
    // Quotes around a word are not part of it, and neither is a trailing apostrophe.
    QCOMPARE(wordTexts(QStringLiteral("\"rock 'n' roll\" 'Quoted' dogs' 3rd")),
             (QStringList{"rock", "n", "roll", "Quoted", "dogs", "3rd"}));
    QCOMPARE(wordTexts(QStringLiteral("café naïve über")), (QStringList{"café", "naïve", "über"}));
    // A hard break inside a paragraph (U+2028) separates words.
    QCOMPARE(wordTexts(QStringLiteral("one two")), (QStringList{"one", "two"}));
    QVERIFY(wordTexts(QString()).isEmpty());

    const auto spans = SpellChecker::words(QStringLiteral("ab cd"));
    QCOMPARE(spans.size(), 2);
    QCOMPARE(spans.at(1).start, 3);
    QCOMPARE(spans.at(1).length, 2);
}

void TestSpell::matchesLanguageTags()
{
    const QStringList installed{"de_DE", "en_GB", "en_US", "fr_FR", "pt_BR", "pt_PT"};
    QCOMPARE(SpellChecker::matchLanguage("en", installed), QStringLiteral("en_US"));  // the usual English
    QCOMPARE(SpellChecker::matchLanguage("en-GB", installed), QStringLiteral("en_GB"));
    QCOMPARE(SpellChecker::matchLanguage("EN_gb", installed), QStringLiteral("en_GB"));
    QCOMPARE(SpellChecker::matchLanguage("de", installed), QStringLiteral("de_DE"));
    QCOMPARE(SpellChecker::matchLanguage("fr-CA", installed), QStringLiteral("fr_FR"));  // region not installed
    QCOMPARE(SpellChecker::matchLanguage("pt", installed), QStringLiteral("pt_PT"));
    QCOMPARE(SpellChecker::matchLanguage("pt", {"pt_BR"}), QStringLiteral("pt_BR"));
    QCOMPARE(SpellChecker::matchLanguage("en", {"en_ZA", "en_GB"}), QStringLiteral("en_GB"));  // first in order
    QCOMPARE(SpellChecker::matchLanguage("nl", installed), QString());
    QCOMPARE(SpellChecker::matchLanguage("", installed), QString());
    QCOMPARE(SpellChecker::matchLanguage("en", {}), QString());
    QCOMPARE(SpellChecker::matchLanguage("fi", {"fi"}), QStringLiteral("fi"));  // a dictionary without a region
}

void TestSpell::flagsWordsThatAreNotInTheDictionary()
{
    FakeBackend *fake = nullptr;
    SpellChecker checker(makeFakeBackend(&fake));
    QVERIFY(checker.hasBackend());
    QVERIFY(checker.setLanguage("en"));
    QCOMPARE(checker.language(), QStringLiteral("en_US"));
    QCOMPARE(fake->current, QStringLiteral("en_US"));

    const QString text = QStringLiteral("The quick brwon fox jumps ovre the lazy dog.");
    QCOMPARE(badWords(checker, text), (QStringList{"brwon", "ovre"}));
    const auto spans = checker.misspellings(text);
    QCOMPARE(spans.at(0).start, 10);
    QCOMPARE(spans.at(0).length, 5);

    // Capitals and curly apostrophes do not change the verdict.
    QVERIFY(checker.isCorrect("The"));
    QVERIFY(checker.isCorrect("DON’T"));
    QVERIFY(!checker.isCorrect("dont"));

    QVERIFY(!checker.setLanguage("nl"));
    QVERIFY(checker.language().isEmpty());
    QVERIFY(badWords(checker, text).isEmpty());
}

void TestSpell::skipsNumbersAndSingleLetters()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QCOMPARE(badWords(checker, QStringLiteral("x 3rd 1984 B2B q zzz")), (QStringList{"zzz"}));
}

void TestSpell::inactiveCheckerFlagsNothing()
{
    SpellChecker none;
    none.setBackend(nullptr);
    QVERIFY(!none.hasBackend());
    QVERIFY(!none.setLanguage("en"));
    QVERIFY(none.languages().isEmpty());
    QVERIFY(none.isCorrect("anythingg"));
    QVERIFY(none.suggestions("anythingg").isEmpty());
    QVERIFY(badWords(none, QStringLiteral("anythingg")).isEmpty());

    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QSignalSpy changed(&checker, &SpellChecker::changed);
    checker.setEnabled(false);
    QCOMPARE(changed.count(), 1);
    QVERIFY(!checker.isActive());
    QVERIFY(badWords(checker, QStringLiteral("brwon")).isEmpty());
    checker.setEnabled(false);  // no change, no signal
    QCOMPARE(changed.count(), 1);
    checker.setEnabled(true);
    QCOMPARE(badWords(checker, QStringLiteral("brwon")), (QStringList{"brwon"}));
}

void TestSpell::projectWordsAreAcceptedWithoutRegardToCase()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QSignalSpy words(&checker, &SpellChecker::personalWordsChanged);
    QSignalSpy changed(&checker, &SpellChecker::changed);

    QCOMPARE(badWords(checker, QStringLiteral("Zarnak walked home")), (QStringList{"Zarnak"}));
    checker.addWord(QStringLiteral("  Zarnak "));
    QCOMPARE(words.count(), 1);
    QVERIFY(changed.count() >= 1);
    QCOMPARE(checker.personalWords(), (QStringList{"Zarnak"}));
    QVERIFY(badWords(checker, QStringLiteral("Zarnak ZARNAK zarnak")).isEmpty());

    checker.addWord(QStringLiteral("zarnak"));  // already there
    checker.addWord(QString());
    QCOMPARE(words.count(), 1);

    checker.addWord(QStringLiteral("Ambrose"));
    checker.addWord(QStringLiteral("d’Arcy"));  // stored with a straight apostrophe
    QCOMPARE(checker.personalWords(), (QStringList{"Ambrose", "d'Arcy", "Zarnak"}));
    QVERIFY(badWords(checker, QStringLiteral("d’Arcy d'Arcy")).isEmpty());

    // Loading a list is not a change the project has to save.
    words.clear();
    checker.setPersonalWords({"Borin", "borin", "Aela", ""});
    QCOMPARE(words.count(), 0);
    QCOMPARE(checker.personalWords(), (QStringList{"Aela", "Borin"}));
    QCOMPARE(badWords(checker, QStringLiteral("Zarnak Borin")), (QStringList{"Zarnak"}));
}

void TestSpell::possessivesOfProjectWords()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QCOMPARE(badWords(checker, QStringLiteral("Zarnak's")), (QStringList{"Zarnak's"}));
    checker.addWord(QStringLiteral("Zarnak"));
    QVERIFY(badWords(checker, QStringLiteral("Zarnak's Zarnak’s")).isEmpty());
    QCOMPARE(badWords(checker, QStringLiteral("Zarnaks")), (QStringList{"Zarnaks"}));  // not a possessive
}

void TestSpell::ignoredWordsLastForTheSession()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QSignalSpy words(&checker, &SpellChecker::personalWordsChanged);
    checker.ignoreWord(QStringLiteral("brwon"));
    QVERIFY(badWords(checker, QStringLiteral("brwon Brwon")).isEmpty());
    QCOMPARE(words.count(), 0);  // nothing to save
    QVERIFY(checker.personalWords().isEmpty());
    checker.clearIgnoredWords();
    QCOMPARE(badWords(checker, QStringLiteral("brwon")), (QStringList{"brwon"}));
}

void TestSpell::removingProjectWords()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    checker.setPersonalWords({"Aela", "Borin"});
    QSignalSpy words(&checker, &SpellChecker::personalWordsChanged);
    checker.removeWords({"borin", "Missing"});
    QCOMPARE(words.count(), 1);
    QCOMPARE(checker.personalWords(), (QStringList{"Aela"}));
    QCOMPARE(badWords(checker, QStringLiteral("Aela Borin")), (QStringList{"Borin"}));
    checker.removeWords({"Missing"});
    QCOMPARE(words.count(), 1);
}

void TestSpell::suggestionsKeepCurlyApostrophes()
{
    FakeBackend *fake = nullptr;
    SpellChecker checker(makeFakeBackend(&fake));
    QVERIFY(checker.setLanguage("en"));
    fake->suggestionMap.insert(QStringLiteral("wouldnt"), {QStringLiteral("wouldn't"), QStringLiteral("woulden")});
    QCOMPARE(checker.suggestions("brwon"), (QStringList{"brown", "brawn"}));
    QCOMPARE(checker.suggestions("brwon", 1), (QStringList{"brown"}));
    QCOMPARE(checker.suggestions("wouldnt"), (QStringList{"wouldn't", "woulden"}));

    fake->suggestionMap.insert(QStringLiteral("can't"), {QStringLiteral("can't"), QStringLiteral("cant")});
    QCOMPARE(checker.suggestions(QStringLiteral("can’t")),
             (QStringList{QStringLiteral("can’t"), QStringLiteral("cant")}));
}

void TestSpell::languageChangeRechecksText()
{
    FakeBackend *fake = nullptr;
    SpellChecker checker(makeFakeBackend(&fake));
    QVERIFY(checker.setLanguage("en"));
    QVERIFY(!checker.isCorrect("colour"));
    QSignalSpy changed(&checker, &SpellChecker::changed);
    QVERIFY(checker.setLanguage("en-GB"));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(checker.language(), QStringLiteral("en_GB"));
    QVERIFY(checker.setLanguage("en-GB"));  // the same again changes nothing
    QCOMPARE(changed.count(), 1);

    fake->known.insert(QStringLiteral("colour"));  // what a British dictionary would say
    checker.setLanguage("de");
    checker.setLanguage("en-GB");
    QVERIFY(checker.isCorrect("colour"));  // the answer for the old dictionary is gone
}

void TestSpell::highlighterUnderlinesWithoutEditing()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("The quick brwon fox.\nSecond ovre line"));
    doc.documentLayout();  // a document reports edits to its highlighter once it has a layout, as in an editor
    SpellHighlighter highlighter(&doc, &checker);
    doc.setModified(false);

    highlighter.rehighlight();
    QCOMPARE(underlined(doc, 0), (QList<QPair<int, int>>{{10, 5}}));
    QCOMPARE(underlined(doc, 1), (QList<QPair<int, int>>{{7, 4}}));
    QVERIFY(!doc.isModified());

    QTextCursor cursor(&doc);
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QStringLiteral(" zzzz"));
    QCOMPARE(underlined(doc, 1), (QList<QPair<int, int>>{{7, 4}, {17, 4}}));
    QVERIFY(doc.isModified());  // from the typing itself
    doc.setModified(false);
    highlighter.rehighlight();
    QVERIFY(!doc.isModified());
    QCOMPARE(doc.toPlainText(), QStringLiteral("The quick brwon fox.\nSecond ovre line zzzz"));
}

void TestSpell::highlighterFollowsTheChecker()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("brwon fox"));
    SpellHighlighter highlighter(&doc, &checker);
    highlighter.rehighlight();
    QCOMPARE(underlined(doc).size(), 1);

    checker.addWord(QStringLiteral("brwon"));
    QCOMPARE(underlined(doc).size(), 0);
    checker.removeWords({"brwon"});
    QCOMPARE(underlined(doc).size(), 1);
    checker.setEnabled(false);
    QCOMPARE(underlined(doc).size(), 0);
    checker.setEnabled(true);
    checker.ignoreWord(QStringLiteral("brwon"));
    QCOMPARE(underlined(doc).size(), 0);
}

void TestSpell::contextMenuOffersCorrections()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    EditorWidget editor;
    editor.setSpellChecker(&checker);
    editor.resize(700, 300);
    editor.setColumnWidth(0);
    editor.setPlainText(QStringLiteral("The quick brwon fox"));
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));

    auto menuAt = [&](int position) {
        QTextCursor cursor(editor.document());
        cursor.setPosition(position);
        return std::unique_ptr<QMenu>(editor.buildContextMenu(editor.cursorRect(cursor).center()));
    };
    auto texts = [](const QMenu &menu) {
        QStringList list;
        for (const QAction *action : menu.actions())
            if (!action->isSeparator())
                list << action->text();
        return list;
    };

    auto menu = menuAt(12);
    const QStringList onWord = texts(*menu);
    QVERIFY2(onWord.size() > 4, qPrintable(onWord.join('|')));
    QCOMPARE(onWord.at(0), QStringLiteral("brown"));
    QCOMPARE(onWord.at(1), QStringLiteral("brawn"));
    QCOMPARE(onWord.at(2), QStringLiteral("Add \"brwon\" to Project Dictionary"));
    QCOMPARE(onWord.at(3), QStringLiteral("Ignore All"));

    menu = menuAt(5);
    for (const QString &text : texts(*menu))
        QVERIFY2(!text.startsWith(QLatin1String("Add \"")) && text != QLatin1String("Ignore All"), qPrintable(text));

    menu = menuAt(12);
    menu->actions().at(0)->trigger();
    QCOMPARE(editor.toPlainText(), QStringLiteral("The quick brown fox"));

    editor.setPlainText(QStringLiteral("The quick zzzz fox"));
    menu = menuAt(12);
    const QStringList none = texts(*menu);
    QCOMPARE(none.at(0), QStringLiteral("No suggestions"));
    QVERIFY(!menu->actions().at(0)->isEnabled());

    QSignalSpy added(&checker, &SpellChecker::personalWordsChanged);
    for (QAction *action : menu->actions()) {
        if (action->text().startsWith(QLatin1String("Add \""))) {
            action->trigger();
            break;
        }
    }
    QCOMPARE(added.count(), 1);
    QCOMPARE(checker.personalWords(), (QStringList{"zzzz"}));

    editor.setPlainText(QStringLiteral("The quick brwon fox"));
    checker.setEnabled(false);
    menu = menuAt(12);
    for (const QString &text : texts(*menu))
        QVERIFY2(text != QLatin1String("brown"), qPrintable(text));
}

void TestSpell::correctionKeepsFormatting()
{
    SpellChecker checker(makeFakeBackend());
    QVERIFY(checker.setLanguage("en"));
    EditorWidget editor;
    editor.setSpellChecker(&checker);
    editor.resize(700, 300);
    editor.setColumnWidth(0);
    editor.setPlainText(QStringLiteral("The quick brwon fox"));
    QTextCursor word(editor.document());
    word.setPosition(10);
    word.setPosition(15, QTextCursor::KeepAnchor);
    QTextCharFormat italic;
    italic.setFontItalic(true);
    word.mergeCharFormat(italic);
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));

    QTextCursor inside(editor.document());
    inside.setPosition(12);
    std::unique_ptr<QMenu> menu(editor.buildContextMenu(editor.cursorRect(inside).center()));
    menu->actions().at(0)->trigger();

    QCOMPARE(editor.toPlainText(), QStringLiteral("The quick brown fox"));
    QTextCursor probe(editor.document());
    probe.setPosition(12);
    QVERIFY(probe.charFormat().fontItalic());
    probe.setPosition(5);
    QVERIFY(!probe.charFormat().fontItalic());
    editor.undo();  // one step brings the misspelling back
    QCOMPARE(editor.toPlainText(), QStringLiteral("The quick brwon fox"));
}

void TestSpell::systemEndToEnd()
{
    SpellChecker checker;  // the real backend: Enchant on Linux, the Windows spell checker on Windows
    if (!checker.hasBackend())
        QSKIP("Built without a spelling library");
    if (checker.languages().isEmpty())
        QSKIP("The spelling library has no dictionaries installed");
    if (!checker.setLanguage("en"))
        QSKIP("No English dictionary installed");
    QVERIFY(checker.language().startsWith(QLatin1String("en")));

    QVERIFY(checker.isCorrect("house"));
    QVERIFY(checker.isCorrect("House"));
    QVERIFY(!checker.isCorrect("hosue"));
    QVERIFY(checker.isCorrect("don't"));
    QVERIFY(checker.isCorrect("don’t"));  // curly apostrophe
    const QStringList suggestions = checker.suggestions("hosue");
    const QString shown = QStringLiteral("suggestions for hosue from the %1: [%2]")
                              .arg(checker.backendName(), suggestions.join(QStringLiteral(", ")));
    qInfo("%s", qPrintable(shown));  // in the log of a passing run too
    QVERIFY2(!suggestions.isEmpty(), qPrintable(shown));
    QVERIFY2(!suggestions.contains(QStringLiteral("hosue")), qPrintable(shown));
    // Which words a dictionary offers is up to the dictionary. Enchant's English one offers "house".
    // The Windows one lists "hose" and "housed" and leaves "house" to its autocorrection, which the
    // backend adds, so the exact list is only checked for Enchant.
    if (checker.backendName() == QLatin1String("Enchant"))
        QVERIFY2(suggestions.contains(QStringLiteral("house")), qPrintable(shown));

    const QString text = QStringLiteral("The hosue stood near Zarnak’s gate, and it’s old.");
    QCOMPARE(badWords(checker, text), (QStringList{"hosue", QStringLiteral("Zarnak’s")}));
    checker.addWord(QStringLiteral("Zarnak"));
    QCOMPARE(badWords(checker, text), (QStringList{"hosue"}));
}

QTEST_MAIN(TestSpell)
#include "test_spell.moc"
