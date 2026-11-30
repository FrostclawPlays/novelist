// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include <QtTest>

#include <functional>

#include <QAction>
#include <QDir>
#include <QDockWidget>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

#include "codexpanel.h"
#include "editorwidget.h"
#include "findbar.h"
#include "mainwindow.h"
#include "manuscripttree.h"
#include "markdownio.h"
#include "aboutdialog.h"
#include "searchresults.h"
#include "snapshotcomparedialog.h"
#include "snapshotspanel.h"
#include "spellchecker.h"

#include "fakespell.h"

namespace {

// "A,B,C|D" means chapter one holds scenes A, B, C and chapter two holds D.
QString shape(ManuscriptTree *tree)
{
    QStringList chapters;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QStringList scenes;
        for (int j = 0; j < tree->topLevelItem(i)->childCount(); ++j)
            scenes << tree->topLevelItem(i)->child(j)->text(0);
        chapters << scenes.join(QLatin1Char(','));
    }
    return chapters.join(QLatin1Char('|'));
}

void buildAbcd(MainWindow &w)
{
    ManuscriptTree *tree = w.tree();
    w.newScene();
    w.newScene();
    w.newChapter();
    const QStringList names{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("D")};
    int n = 0;
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
        for (int j = 0; j < tree->topLevelItem(i)->childCount(); ++j)
            tree->topLevelItem(i)->child(j)->setText(0, names.at(n++));
}

void setSceneText(MainWindow &w, const QString &text)
{
    QTextCursor cursor(w.editor()->document());
    cursor.select(QTextCursor::Document);
    cursor.insertText(text);
}

// Three scenes in one chapter. "train" appears twice in the first and twice in the third.
QStringList buildTrainStory(MainWindow &w)
{
    QStringList ids{w.currentSceneId()};
    setSceneText(w, QStringLiteral("The train left. Another train came."));
    w.newScene();
    ids << w.currentSceneId();
    setSceneText(w, QStringLiteral("Nothing happened here."));
    w.newScene();
    ids << w.currentSceneId();
    setSceneText(w, QStringLiteral("A Train, a train."));
    return ids;
}

QString selectedText(MainWindow &w)
{
    return w.editor()->textCursor().selectedText();
}

QString findStatus(MainWindow &w)
{
    return w.findBar()->findChild<QLabel *>(QStringLiteral("statusLabel"))->text();
}

void click(MainWindow &w, const char *buttonName)
{
    auto *button = w.findBar()->findChild<QPushButton *>(QString::fromLatin1(buttonName));
    QVERIFY2(button, buttonName);
    QTest::mouseClick(button, Qt::LeftButton);
}

// Answers the next modal message box with the given button.
void answerNextDialog(QMessageBox::StandardButton answer)
{
    QTimer::singleShot(0, qApp, [answer] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) {
            answerNextDialog(answer);  // not shown yet
            return;
        }
        box->button(answer)->click();
    });
}

// Answers the next modal input dialog: types the text and presses OK, or presses Cancel.
void answerNextInput(const QString &text, bool accept = true)
{
    QTimer::singleShot(0, qApp, [text, accept] {
        auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        if (!dialog) {
            answerNextInput(text, accept);  // not shown yet
            return;
        }
        dialog->setTextValue(text);
        if (accept)
            dialog->accept();
        else
            dialog->reject();
    });
}

// Runs a step on the next modal dialog of type T, then closes it by pressing the named button.
template <typename T>
void useNextDialog(const std::function<void(T *)> &inspect, const char *buttonToPress = nullptr)
{
    QTimer::singleShot(0, qApp, [inspect, buttonToPress] {
        auto *dialog = qobject_cast<T *>(QApplication::activeModalWidget());
        if (!dialog) {
            useNextDialog<T>(inspect, buttonToPress);
            return;
        }
        inspect(dialog);
        if (buttonToPress) {
            auto *button = dialog->template findChild<QPushButton *>(QString::fromLatin1(buttonToPress));
            if (button) {
                button->click();
                return;
            }
        }
        dialog->reject();
    });
}

// The snapshot panel's list rows, as "title | details".
QStringList snapshotRows(MainWindow &w)
{
    QStringList rows;
    auto *list = w.snapshotsPanel()->findChild<QListWidget *>(QStringLiteral("snapshotList"));
    for (int i = 0; list && i < list->count(); ++i)
        rows << list->item(i)->text().replace(QLatin1Char('\n'), QStringLiteral(" | "));
    return rows;
}

void clickPanel(MainWindow &w, const char *buttonName)
{
    auto *button = w.snapshotsPanel()->findChild<QPushButton *>(QString::fromLatin1(buttonName));
    QVERIFY2(button, buttonName);
    QVERIFY2(button->isEnabled(), buttonName);
    QTest::mouseClick(button, Qt::LeftButton);
}

QString diskText(const MainWindow &w, const Snapshot &snapshot)
{
    Project p = w.project();
    QString text;
    p.readSnapshot(snapshot, &text);
    return text;
}

FakeBackend *useFakeDictionary(MainWindow &w)
{
    FakeBackend *fake = nullptr;
    w.spellChecker()->setBackend(makeFakeBackend(&fake));
    w.spellChecker()->setLanguage(w.project().language);
    return fake;
}

QStringList underlinedWords(const QTextDocument *doc)
{
    QStringList words;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (const QTextLayout::FormatRange &range : block.layout()->formats()) {
            if (range.format.underlineStyle() == QTextCharFormat::SpellCheckUnderline)
                words << block.text().mid(range.start, range.length);
        }
    }
    return words;
}

QAction *actionNamed(MainWindow &w, const char *name)
{
    auto *action = w.findChild<QAction *>(QString::fromLatin1(name));
    return action;
}

}  // namespace

class TestGui : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void createTypeSaveReload();
    void switchingScenesKeepsTextAndUndo();
    void moveAndReorder();
    void dropRules();
    void codexPanelPersists();
    void deletingMovesFilesToTrash();
    void typewriterCentersTheCursor();
    void focusModeHidesAndRestoresChrome();
    void findStepsThroughScenesAndWraps();
    void findHighlightsAndCounts();
    void replaceCurrentThenMoveOn();
    void replaceAllInSceneCanBeUndone();
    void replaceAllInManuscriptKeepsSnapshots();
    void replaceAllInManuscriptCanBeCancelled();
    void findAllListsAndJumps();
    void badPatternsAreReported();
    void findBarInFocusMode();
    void spellingUnderlinesWordsInTheEditor();
    void spellingNeverMarksTheProjectModified();
    void projectDictionaryIsSavedAndReloaded();
    void misspelledWordsCanBeSteppedThrough();
    void spellingLanguageFollowsTheProject();
    void spellingMenuNeedsADictionaryLibrary();
    void takingASnapshotKeepsTheText();
    void snapshotsNeedASceneWithText();
    void snapshotPanelFollowsTheOpenScene();
    void compareDialogMarksRemovedAndAddedText();
    void compareFromThePanelAndRestoreFromTheDialog();
    void restoreBringsBackTheTextAndCanBeUndone();
    void restoreKeepsWhatItReplaces();
    void restoreCanBeCancelled();
    void deletingASnapshotMovesItToTrash();
    void snapshotsSurviveReopeningAndLeaveWithTheirScene();
    void snapshotsDockFollowsFocusMode();
    void snapshotMenuCommand();
    void replaceAllSkipsScenesThatAlreadyHaveThatSnapshot();
    void aboutDialogDescribesTheApplication();
};

void TestGui::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("NovelistTest"));
    QCoreApplication::setApplicationName(QStringLiteral("novelist-test"));
    QSettings().clear();
}

void TestGui::createTypeSaveReload()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(!w.hasProject());

    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Test Book"), QStringLiteral("Tester")));
    QVERIFY(w.hasProject());
    const QString sceneId = w.currentSceneId();
    QVERIFY(!sceneId.isEmpty());
    QVERIFY(!w.editor()->isReadOnly());

    QTest::keyClicks(w.editor(), QStringLiteral("Hello brave new world."));
    QTRY_COMPARE(w.tree()->totalWords(), 4);

    QVERIFY(w.saveAll());
    Project onDisk;
    QString error;
    QVERIFY2(Project::load(w.project().rootDir, &onDisk, &error), qPrintable(error));
    QVERIFY(onDisk.sceneMarkdown.value(sceneId).contains(QStringLiteral("Hello brave new world.")));
}

void TestGui::switchingScenesKeepsTextAndUndo()
{
    QTemporaryDir tmp;
    MainWindow w;
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Switching"), QString()));
    const QString first = w.currentSceneId();
    QTest::keyClicks(w.editor(), QStringLiteral("First scene text"));

    w.newScene();
    const QString second = w.currentSceneId();
    QVERIFY(second != first);
    QVERIFY(w.editor()->toPlainText().isEmpty());
    QTest::keyClicks(w.editor(), QStringLiteral("Second scene text"));

    w.tree()->setCurrentItem(w.tree()->itemForId(first));
    QCOMPARE(w.currentSceneId(), first);
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("First scene text"));
    QVERIFY(w.editor()->document()->isUndoAvailable());

    w.tree()->setCurrentItem(w.tree()->itemForId(second));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("Second scene text"));

    w.tree()->setCurrentItem(w.tree()->topLevelItem(0));
    QCOMPARE(w.currentSceneId(), second);
}

void TestGui::moveAndReorder()
{
    QTemporaryDir tmp;
    MainWindow w;
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Reorder"), QString()));
    ManuscriptTree *tree = w.tree();
    buildAbcd(w);
    QCOMPARE(shape(tree), QStringLiteral("A,B,C|D"));

    QSignalSpy changed(tree, &ManuscriptTree::structureChanged);
    auto select = [&](const QString &text) {
        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            if (tree->topLevelItem(i)->text(0) == text)
                return tree->setCurrentItem(tree->topLevelItem(i));
            for (int j = 0; j < tree->topLevelItem(i)->childCount(); ++j)
                if (tree->topLevelItem(i)->child(j)->text(0) == text)
                    return tree->setCurrentItem(tree->topLevelItem(i)->child(j));
        }
        QFAIL("item not found");
    };

    select(QStringLiteral("B"));
    tree->moveCurrent(-1);
    QCOMPARE(shape(tree), QStringLiteral("B,A,C|D"));
    tree->moveCurrent(1);
    QCOMPARE(shape(tree), QStringLiteral("A,B,C|D"));

    select(QStringLiteral("C"));
    tree->moveCurrent(1);
    QCOMPARE(shape(tree), QStringLiteral("A,B|C,D"));
    tree->moveCurrent(-1);
    QCOMPARE(shape(tree), QStringLiteral("A,B,C|D"));

    select(QStringLiteral("A"));
    tree->moveCurrent(-1);
    QCOMPARE(shape(tree), QStringLiteral("A,B,C|D"));

    QCOMPARE(changed.count(), 4);
    QCOMPARE(tree->currentItem()->text(0), QStringLiteral("A"));

    // Reordering survives a save and a reload.
    tree->setCurrentItem(tree->topLevelItem(1));
    tree->moveCurrent(-1);
    QCOMPARE(shape(tree), QStringLiteral("D|A,B,C"));
    QVERIFY(w.saveAll());
    Project onDisk;
    QString error;
    QVERIFY2(Project::load(w.project().rootDir, &onDisk, &error), qPrintable(error));
    QCOMPARE(onDisk.chapters.size(), 2);
    QCOMPARE(onDisk.chapters[0].scenes.size(), 1);
    QCOMPARE(onDisk.chapters[0].scenes[0].title, QStringLiteral("D"));
    QCOMPARE(onDisk.chapters[1].scenes.size(), 3);
    QCOMPARE(onDisk.chapters[1].scenes[2].title, QStringLiteral("C"));
}

void TestGui::dropRules()
{
    QTemporaryDir tmp;
    MainWindow w;
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Drops"), QString()));
    ManuscriptTree *tree = w.tree();
    buildAbcd(w);

    QTreeWidgetItem *chapter1 = tree->topLevelItem(0);
    QTreeWidgetItem *chapter2 = tree->topLevelItem(1);
    QTreeWidgetItem *a = chapter1->child(0);
    QTreeWidgetItem *c = chapter1->child(2);
    QTreeWidgetItem *d = chapter2->child(0);
    QTreeWidgetItem *parent = nullptr;
    int index = -1;
    using Pos = ManuscriptTree::DropPosition;

    QVERIFY(tree->resolveDrop(a, c, Pos::BelowItem, &parent, &index));
    QCOMPARE(parent, chapter1);
    QCOMPARE(index, 2);
    tree->moveItemTo(a, parent, index);
    QCOMPARE(shape(tree), QStringLiteral("B,C,A|D"));
    tree->moveItemTo(a, chapter1, 0);
    QCOMPARE(shape(tree), QStringLiteral("A,B,C|D"));

    QVERIFY(tree->resolveDrop(a, chapter2, Pos::OnItem, &parent, &index));
    QCOMPARE(parent, chapter2);
    QCOMPARE(index, 1);
    tree->moveItemTo(a, parent, index);
    QCOMPARE(shape(tree), QStringLiteral("B,C|D,A"));
    tree->moveItemTo(a, chapter1, 0);
    QCOMPARE(shape(tree), QStringLiteral("A,B,C|D"));

    QVERIFY(!tree->resolveDrop(a, nullptr, Pos::OnViewport, &parent, &index));
    QVERIFY(!tree->resolveDrop(a, chapter1, Pos::AboveItem, &parent, &index));
    QVERIFY(!tree->resolveDrop(a, a, Pos::OnItem, &parent, &index));

    QVERIFY(tree->resolveDrop(chapter1, d, Pos::BelowItem, &parent, &index));
    QVERIFY(parent == nullptr);
    QCOMPARE(index, 1);
    QVERIFY(tree->resolveDrop(chapter2, chapter1, Pos::AboveItem, &parent, &index));
    QVERIFY(parent == nullptr);
    QCOMPARE(index, 0);
    QVERIFY(!tree->resolveDrop(chapter1, chapter1->child(1), Pos::BelowItem, &parent, &index));
    tree->moveItemTo(chapter2, nullptr, 0);
    QCOMPARE(shape(tree), QStringLiteral("D|A,B,C"));
}

void TestGui::codexPanelPersists()
{
    QTemporaryDir tmp;
    MainWindow w;
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Codex"), QString()));
    CodexPanel *codex = w.codex();

    const QString id = codex->addEntry(QStringLiteral("Character"), QStringLiteral("Ada"));
    codex->addEntry(QStringLiteral("Place"), QStringLiteral("Harbor Town"));
    QCOMPARE(codex->entries().size(), 2);
    QCOMPARE(codex->currentId().isEmpty(), false);

    QVERIFY(w.saveAll());
    const QString file = QDir(w.project().rootDir).filePath(Project::codexFilePath(id));
    QVERIFY(QFileInfo::exists(file));

    Project onDisk;
    QString error;
    QVERIFY2(Project::load(w.project().rootDir, &onDisk, &error), qPrintable(error));
    QCOMPARE(onDisk.codex.size(), 2);

    codex->removeEntry(id);
    QCOMPARE(codex->entries().size(), 1);
    QVERIFY(w.saveAll());
    QVERIFY(!QFileInfo::exists(file));
    QVERIFY(!QDir(QDir(w.project().rootDir).filePath(QStringLiteral(".trash"))).entryList(QDir::Files).isEmpty());
}

void TestGui::deletingMovesFilesToTrash()
{
    QTemporaryDir tmp;
    MainWindow w;
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Deleting"), QString()));
    w.newScene();
    const QString doomed = w.currentSceneId();
    QTest::keyClicks(w.editor(), QStringLiteral("Soon gone"));
    QVERIFY(w.saveAll());
    const QString file = QDir(w.project().rootDir).filePath(Project::sceneFilePath(doomed));
    QVERIFY(QFileInfo::exists(file));

    // deleteCurrent() asks for confirmation; removeItem() is the step behind the dialog.
    w.removeItem(w.tree()->itemForId(doomed));
    QVERIFY(w.tree()->itemForId(doomed) == nullptr);
    QVERIFY(w.saveAll());
    QVERIFY(!QFileInfo::exists(file));
    QVERIFY(!QDir(QDir(w.project().rootDir).filePath(QStringLiteral(".trash"))).entryList(QDir::Files).isEmpty());
}

void TestGui::typewriterCentersTheCursor()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 700);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Typewriter"), QString()));
    EditorWidget *editor = w.editor();

    QTextCursor cursor = editor->textCursor();
    for (int i = 0; i < 150; ++i) {
        cursor.insertText(QStringLiteral("Paragraph number %1 of a rather long scene.").arg(i));
        cursor.insertBlock();
    }
    editor->setTextCursor(cursor);
    QTest::qWait(100);

    editor->setTypewriterMode(true);
    QTest::qWait(50);
    editor->centerOnCursor();
    const int middle = editor->viewport()->height() / 2;
    const int cursorY = editor->cursorRect().center().y();
    QVERIFY2(qAbs(cursorY - middle) <= 30, qPrintable(QStringLiteral("cursor at %1, middle at %2").arg(cursorY).arg(middle)));
}

void TestGui::focusModeHidesAndRestoresChrome()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 700);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));

    w.setFocusMode(true);  // ignored: no project is open yet
    QVERIFY(!w.focusMode());

    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Focus"), QString()));
    auto *treeDock = w.findChild<QDockWidget *>(QStringLiteral("manuscriptDock"));
    auto *codexDock = w.findChild<QDockWidget *>(QStringLiteral("codexDock"));
    QVERIFY(treeDock && codexDock);
    QVERIFY(treeDock->isVisible());
    QVERIFY(codexDock->isVisible());

    w.setFocusMode(true);
    QVERIFY(w.focusMode());
    QVERIFY(w.menuBar()->isHidden());
    QVERIFY(treeDock->isHidden());
    QVERIFY(codexDock->isHidden());

    w.setFocusMode(false);
    QVERIFY(!w.focusMode());
    QVERIFY(!w.menuBar()->isHidden());
    QVERIFY(!treeDock->isHidden());
    QVERIFY(!codexDock->isHidden());
}

void TestGui::findStepsThroughScenesAndWraps()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Find"), QString()));
    const QStringList ids = buildTrainStory(w);

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QTextCursor top(w.editor()->document());
    w.editor()->setTextCursor(top);

    w.showFindBar();
    QVERIFY(w.findBar()->isVisible());
    w.findBar()->setQuery(QStringLiteral("train"));

    w.findNext();
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(selectedText(w), QStringLiteral("train"));
    QCOMPARE(w.editor()->textCursor().selectionStart(), 4);
    w.findNext();
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(w.editor()->textCursor().selectionStart(), 24);
    w.findNext();
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("Train"));
    w.findNext();
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("train"));
    QVERIFY(!findStatus(w).contains(QStringLiteral("continued")));
    w.findNext();
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(w.editor()->textCursor().selectionStart(), 4);
    QVERIFY2(findStatus(w).contains(QStringLiteral("continued")), qPrintable(findStatus(w)));

    w.findPrevious();
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("train"));
    w.findPrevious();
    QCOMPARE(selectedText(w), QStringLiteral("Train"));
    w.findPrevious();
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(w.editor()->textCursor().selectionStart(), 24);

    w.findBar()->setOptions(true, false, false);
    w.findBar()->setQuery(QStringLiteral("Train"));
    w.editor()->setTextCursor(QTextCursor(w.editor()->document()));
    w.findNext();
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("Train"));
    w.findNext();  // the only match: stays put and says it wrapped
    QCOMPARE(selectedText(w), QStringLiteral("Train"));

    w.findBar()->setQuery(QStringLiteral("zebra"));
    w.findNext();
    QVERIFY2(findStatus(w).contains(QStringLiteral("No matches")), qPrintable(findStatus(w)));
}

void TestGui::findHighlightsAndCounts()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Highlights"), QString()));
    const QStringList ids = buildTrainStory(w);
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));

    QVERIFY(w.editor()->extraSelections().isEmpty());
    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    QCOMPARE(w.editor()->extraSelections().size(), 2);
    QVERIFY2(findStatus(w).startsWith(QStringLiteral("2 match")), qPrintable(findStatus(w)));

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(1)));
    QCOMPARE(w.editor()->extraSelections().size(), 0);
    QVERIFY(findStatus(w).startsWith(QStringLiteral("No matches")));
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(2)));
    QCOMPARE(w.editor()->extraSelections().size(), 2);
    QTextCursor end(w.editor()->document());
    end.movePosition(QTextCursor::End);
    end.insertText(QStringLiteral(" Train!"));
    QTRY_COMPARE(w.editor()->extraSelections().size(), 3);

    QVERIFY(w.saveAll());
    w.findBar()->setQuery(QStringLiteral("t"));
    QVERIFY(!w.editor()->document()->isModified());

    w.hideFindBar();
    QVERIFY(!w.findBar()->isVisible());
    QVERIFY(w.editor()->extraSelections().isEmpty());
}

void TestGui::replaceCurrentThenMoveOn()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Replace"), QString()));
    const QStringList ids = buildTrainStory(w);
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    w.editor()->setTextCursor(QTextCursor(w.editor()->document()));

    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    w.findBar()->setReplacement(QStringLiteral("tram"));

    click(w, "replaceButton");
    QCOMPARE(selectedText(w), QStringLiteral("train"));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("The train left. Another train came."));

    click(w, "replaceButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("The tram left. Another train came."));
    QCOMPARE(selectedText(w), QStringLiteral("train"));
    QCOMPARE(w.editor()->textCursor().selectionStart(), 23);

    click(w, "replaceButton");
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("Train"));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("A Train, a train."));
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("The tram left. Another tram came."));
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(2)));

    QTextCursor partial(w.editor()->document());
    partial.setPosition(1);
    partial.setPosition(4, QTextCursor::KeepAnchor);
    w.editor()->setTextCursor(partial);
    const QString before = w.editor()->toPlainText();
    click(w, "replaceButton");
    QCOMPARE(w.editor()->toPlainText(), before);
    QCOMPARE(selectedText(w), QStringLiteral("train"));
}

void TestGui::replaceAllInSceneCanBeUndone()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("ReplaceScene"), QString()));
    const QStringList ids = buildTrainStory(w);

    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    w.findBar()->setReplacement(QStringLiteral("tram"));
    click(w, "replaceSceneButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("A tram, a tram."));
    QVERIFY2(findStatus(w).contains(QStringLiteral("Replaced 2")), qPrintable(findStatus(w)));

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("The train left. Another train came."));

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(2)));
    w.editor()->undo();
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("A Train, a train."));
}

void TestGui::replaceAllInManuscriptKeepsSnapshots()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("ReplaceAll"), QString()));
    const QStringList ids = buildTrainStory(w);
    QVERIFY(w.saveAll());

    // Scene one is saved but not open any more; scene three is open with an unsaved edit.
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(2)));
    QTextCursor end(w.editor()->document());
    end.movePosition(QTextCursor::End);
    end.insertText(QStringLiteral(" train"));

    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    w.findBar()->setReplacement(QStringLiteral("tram"));
    answerNextDialog(QMessageBox::Yes);
    click(w, "replaceManuscriptButton");

    QVERIFY2(findStatus(w).contains(QStringLiteral("Replaced 5 matches in 2 scenes")), qPrintable(findStatus(w)));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("A tram, a tram. tram"));

    Project onDisk;
    QString error;
    QVERIFY2(Project::load(w.project().rootDir, &onDisk, &error), qPrintable(error));
    QCOMPARE(onDisk.sceneMarkdown.value(ids.at(0)), QStringLiteral("The tram left. Another tram came.\n"));
    QCOMPARE(onDisk.sceneMarkdown.value(ids.at(1)), QStringLiteral("Nothing happened here.\n"));
    QCOMPARE(onDisk.sceneMarkdown.value(ids.at(2)), QStringLiteral("A tram, a tram. tram\n"));

    const QString label = QStringLiteral("Before Replace All: train → tram");
    for (const QString &id : {ids.at(0), ids.at(2)}) {
        const QList<Snapshot> list = w.project().snapshots(id);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().label, label);
        const QString text = diskText(w, list.first());
        QVERIFY2(text.contains(QStringLiteral("train")) || text.contains(QStringLiteral("Train")), qPrintable(text));
        QVERIFY(!text.contains(QStringLiteral("tram")));
    }
    QCOMPARE(diskText(w, w.project().snapshots(ids.at(0)).first()), QStringLiteral("The train left. Another train came.\n"));
    QCOMPARE(diskText(w, w.project().snapshots(ids.at(2)).first()), QStringLiteral("A Train, a train. train\n"));  // the unsaved text too
    QVERIFY(w.project().snapshots(ids.at(1)).isEmpty());
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    QVERIFY2(snapshotRows(w).first().startsWith(label), qPrintable(snapshotRows(w).first()));
    QVERIFY(findStatus(w).contains(QStringLiteral("snapshot")));
    // Nothing goes to .trash any more.
    const QDir trash(QDir(w.project().rootDir).filePath(QStringLiteral(".trash")));
    QVERIFY(trash.entryList({QStringLiteral("*before-replace*")}, QDir::Files).isEmpty());

    w.editor()->undo();
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("A Train, a train. train"));
}

void TestGui::replaceAllInManuscriptCanBeCancelled()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Cancel"), QString()));
    const QStringList ids = buildTrainStory(w);
    QVERIFY(w.saveAll());

    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    w.findBar()->setReplacement(QStringLiteral("tram"));
    answerNextDialog(QMessageBox::Cancel);
    click(w, "replaceManuscriptButton");

    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("A Train, a train."));
    QCOMPARE(w.project().sceneMarkdown.value(ids.at(0)), QStringLiteral("The train left. Another train came.\n"));
    for (const QString &id : ids)
        QVERIFY(w.project().snapshots(id).isEmpty());
    QVERIFY(!QFileInfo::exists(QDir(w.project().rootDir).filePath(QStringLiteral("snapshots"))));
}

void TestGui::findAllListsAndJumps()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("FindAll"), QString()));
    const QStringList ids = buildTrainStory(w);

    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    w.findAll();
    SearchResults *results = w.searchResults();
    QCOMPARE(results->hitCount(), 4);
    QCOMPARE(results->sceneCount(), 2);
    QCOMPARE(results->topLevelItemCount(), 2);
    QVERIFY(results->isVisible());
    QVERIFY2(results->topLevelItem(0)->text(0).endsWith(QStringLiteral("(2)")), qPrintable(results->topLevelItem(0)->text(0)));
    QCOMPARE(results->topLevelItem(0)->childCount(), 2);

    emit results->itemClicked(results->topLevelItem(0)->child(1), 0);
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(selectedText(w), QStringLiteral("train"));
    QCOMPARE(w.editor()->textCursor().selectionStart(), 24);

    emit results->itemClicked(results->topLevelItem(1)->child(0), 0);
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("Train"));

    w.findBar()->setQuery(QStringLiteral("zebra"));
    w.findAll();
    QCOMPARE(results->hitCount(), 0);
    QVERIFY(!results->isVisible());
}

void TestGui::badPatternsAreReported()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Bad"), QString()));
    buildTrainStory(w);

    w.showFindBar();
    w.findBar()->setOptions(false, false, true);
    w.findBar()->setQuery(QStringLiteral("(train"));
    QVERIFY2(findStatus(w).contains(QStringLiteral("Not a valid expression")), qPrintable(findStatus(w)));
    const QString before = w.editor()->toPlainText();
    click(w, "replaceSceneButton");
    QCOMPARE(w.editor()->toPlainText(), before);

    w.findBar()->setQuery(QString());
    QVERIFY(findStatus(w).isEmpty());
    click(w, "findAllButton");
    QVERIFY(!w.searchResults()->isVisible());
}

void TestGui::findBarInFocusMode()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("FocusFind"), QString()));
    buildTrainStory(w);

    w.setFocusMode(true);
    w.showFindBar();
    QVERIFY(w.findBar()->isVisible());
    auto *edit = w.findBar()->findChild<QLineEdit *>(QStringLiteral("findEdit"));
    QVERIFY(edit);
    QTest::keyClicks(edit, QStringLiteral("train"));
    QCOMPARE(w.findBar()->options().query, QStringLiteral("train"));

    // Esc closes the bar first; focus mode stays until Esc is pressed again.
    QTest::keyClick(edit, Qt::Key_Escape);
    QVERIFY(!w.findBar()->isVisible());
    QVERIFY(w.focusMode());
    QTest::keyClick(w.editor(), Qt::Key_Escape);
    QVERIFY(!w.focusMode());
}

void TestGui::spellingUnderlinesWordsInTheEditor()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Spelling"), QString()));
    useFakeDictionary(w);
    QCOMPARE(w.spellChecker()->language(), QStringLiteral("en_US"));

    setSceneText(w, QStringLiteral("The quick brwon fox and zzzz."));
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"brwon", "zzzz"}));

    w.editor()->moveCursor(QTextCursor::End);
    QTest::keyClicks(w.editor(), QStringLiteral(" qqqq"));
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"brwon", "zzzz", "qqqq"}));

    w.spellChecker()->addWord(QStringLiteral("zzzz"));
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"brwon", "qqqq"}));

    QAction *toggle = actionNamed(w, "spellToggleAction");
    QVERIFY(toggle);
    QVERIFY(toggle->isChecked());
    toggle->setChecked(false);
    QVERIFY(underlinedWords(w.editor()->document()).isEmpty());
    toggle->setChecked(true);
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"brwon", "qqqq"}));

    QVERIFY(w.saveAll());
    QCOMPARE(w.project().sceneMarkdown.value(w.currentSceneId()), QStringLiteral("The quick brwon fox and zzzz. qqqq\n"));
}

void TestGui::spellingNeverMarksTheProjectModified()
{
    QTemporaryDir tmp;
    QString root;
    {
        MainWindow w;
        w.resize(1100, 750);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.createProject(tmp.path(), QStringLiteral("Quiet"), QString()));
        setSceneText(w, QStringLiteral("The quick brwon fox."));
        w.newScene();
        setSceneText(w, QStringLiteral("Second ovre scene."));
        QVERIFY(w.saveAll());
        root = w.project().rootDir;
    }

    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openProject(root));
    useFakeDictionary(w);
    QCoreApplication::processEvents();  // the highlighter's delayed first pass
    QVERIFY(!w.isWindowModified());
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"brwon"}));

    // Opening the second scene, switching spell checking, the language, and the ignore list
    // redraw the marks in every open scene. None of that is an edit.
    w.tree()->setCurrentItem(w.tree()->itemForId(w.project().chapters.first().scenes.at(1).id));
    QCoreApplication::processEvents();
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"ovre"}));
    w.spellChecker()->setEnabled(false);
    w.spellChecker()->setEnabled(true);
    w.spellChecker()->setLanguage(QStringLiteral("en-GB"));
    w.spellChecker()->ignoreWord(QStringLiteral("ovre"));
    QCoreApplication::processEvents();
    QVERIFY(underlinedWords(w.editor()->document()).isEmpty());
    QVERIFY(!w.isWindowModified());
    QTest::qWait(50);
    QVERIFY(!w.isWindowModified());
    int sceneDocuments = 0;
    for (const QTextDocument *doc : w.findChildren<QTextDocument *>(QString(), Qt::FindDirectChildrenOnly)) {
        ++sceneDocuments;  // scene documents belong to the window itself
        QVERIFY2(!doc->isModified(), qPrintable(doc->toPlainText()));
    }
    QVERIFY(sceneDocuments >= 2);  // both scenes, and the empty placeholder
}

void TestGui::projectDictionaryIsSavedAndReloaded()
{
    QTemporaryDir tmp;
    QString root;
    {
        MainWindow w;
        w.resize(1100, 750);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.createProject(tmp.path(), QStringLiteral("Names"), QString()));
        useFakeDictionary(w);
        setSceneText(w, QStringLiteral("Zarnak walked home."));
        QVERIFY(w.saveAll());
        QVERIFY(!w.isWindowModified());
        QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"Zarnak"}));

        w.spellChecker()->addWord(QStringLiteral("Zarnak"));
        QVERIFY(w.isWindowModified());
        QVERIFY(w.saveAll());
        QCOMPARE(w.project().dictionary, (QStringList{"Zarnak"}));
        root = w.project().rootDir;
    }

    Project onDisk;
    QString error;
    QVERIFY2(Project::load(root, &onDisk, &error), qPrintable(error));
    QCOMPARE(onDisk.dictionary, (QStringList{"Zarnak"}));

    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openProject(root));
    useFakeDictionary(w);
    w.spellChecker()->setPersonalWords(w.project().dictionary);  // the fake replaced nothing; this mirrors opening
    QCOMPARE(w.spellChecker()->personalWords(), (QStringList{"Zarnak"}));
    QVERIFY(underlinedWords(w.editor()->document()).isEmpty());
    QVERIFY(!w.isWindowModified());

    w.spellChecker()->removeWords({"Zarnak"});
    QVERIFY(w.isWindowModified());
    QCOMPARE(underlinedWords(w.editor()->document()), (QStringList{"Zarnak"}));
    QVERIFY(w.saveAll());
    QVERIFY(Project::load(root, &onDisk, &error));
    QVERIFY(onDisk.dictionary.isEmpty());

    w.spellChecker()->addWord(QStringLiteral("Aela"));
    QVERIFY(w.saveAll());
    QTemporaryDir other;
    QVERIFY(w.createProject(other.path(), QStringLiteral("Other"), QString()));
    QVERIFY(w.spellChecker()->personalWords().isEmpty());
}

void TestGui::misspelledWordsCanBeSteppedThrough()
{
    QTemporaryDir tmp;
    QString root;
    QStringList ids;
    {
        MainWindow w;
        w.resize(1100, 750);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.createProject(tmp.path(), QStringLiteral("Stepping"), QString()));
        ids << w.currentSceneId();
        setSceneText(w, QStringLiteral("The train left zzzz and then qqqq."));
        w.newScene();
        ids << w.currentSceneId();
        setSceneText(w, QStringLiteral("Nothing happened here."));
        w.newScene();
        ids << w.currentSceneId();
        setSceneText(w, QStringLiteral("She walked home brwon."));
        QVERIFY(w.saveAll());
        root = w.project().rootDir;
    }

    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openProject(root));
    useFakeDictionary(w);
    QCOMPARE(w.currentSceneId(), ids.at(0));
    w.editor()->setTextCursor(QTextCursor(w.editor()->document()));

    w.nextMisspelling();
    QCOMPARE(selectedText(w), QStringLiteral("zzzz"));
    w.nextMisspelling();
    QCOMPARE(selectedText(w), QStringLiteral("qqqq"));
    w.nextMisspelling();
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("brwon"));
    w.nextMisspelling();
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(selectedText(w), QStringLiteral("zzzz"));
    QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("other end")), qPrintable(w.statusBar()->currentMessage()));

    w.previousMisspelling();
    QCOMPARE(w.currentSceneId(), ids.at(2));
    QCOMPARE(selectedText(w), QStringLiteral("brwon"));
    w.previousMisspelling();
    QCOMPARE(w.currentSceneId(), ids.at(0));
    QCOMPARE(selectedText(w), QStringLiteral("qqqq"));

    for (const char *word : {"zzzz", "qqqq", "brwon"})
        w.spellChecker()->addWord(QString::fromLatin1(word));
    const QString before = selectedText(w);
    w.nextMisspelling();
    QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("No misspelled")), qPrintable(w.statusBar()->currentMessage()));
    QCOMPARE(selectedText(w), before);

    w.spellChecker()->setEnabled(false);
    w.nextMisspelling();
    QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("turned off")), qPrintable(w.statusBar()->currentMessage()));
}

void TestGui::spellingLanguageFollowsTheProject()
{
    QTemporaryDir tmp;
    QString root;
    {
        MainWindow w;
        w.resize(1100, 750);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.createProject(tmp.path(), QStringLiteral("Language"), QString()));
        FakeBackend *fake = useFakeDictionary(w);
        QCOMPARE(w.project().language, QStringLiteral("en"));
        QCOMPARE(fake->current, QStringLiteral("en_US"));
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.saveAll());
        QVERIFY(!w.isWindowModified());

        auto *menu = w.findChild<QMenu *>(QStringLiteral("spellLanguageMenu"));
        QVERIFY(menu);
        emit menu->aboutToShow();  // the menu is built when it opens
        QStringList checked;
        QAction *british = nullptr;
        for (QAction *action : menu->actions()) {
            if (action->isChecked())
                checked << action->text();
            if (action->text().contains(QStringLiteral("[en_GB]")))
                british = action;
        }
        QCOMPARE(menu->actions().size(), 3);  // de_DE, en_GB, en_US
        QCOMPARE(checked.size(), 1);
        QVERIFY2(checked.first().contains(QStringLiteral("[en_US]")), qPrintable(checked.first()));
        QVERIFY(british);

        british->trigger();
        QCOMPARE(fake->current, QStringLiteral("en_GB"));
        QCOMPARE(w.project().language, QStringLiteral("en-GB"));  // the form EPUB wants
        QVERIFY(w.isWindowModified());
        QVERIFY(w.saveAll());
        root = w.project().rootDir;
    }

    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openProject(root));
    FakeBackend *fake = useFakeDictionary(w);
    QCOMPARE(w.project().language, QStringLiteral("en-GB"));
    QCOMPARE(fake->current, QStringLiteral("en_GB"));
}

void TestGui::spellingMenuNeedsADictionaryLibrary()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1100, 750);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("NoLibrary"), QString()));
    useFakeDictionary(w);

    QAction *next = actionNamed(w, "nextMisspellingAction");
    QAction *toggle = actionNamed(w, "spellToggleAction");
    auto *language = w.findChild<QMenu *>(QStringLiteral("spellLanguageMenu"));
    QVERIFY(next && toggle && language);
    QVERIFY(next->isEnabled());
    QVERIFY(toggle->isEnabled());
    QVERIFY(language->menuAction()->isEnabled());

    w.spellChecker()->setBackend(nullptr);  // a build without a spelling library
    QVERIFY(!next->isEnabled());
    QVERIFY(!toggle->isEnabled());
    QVERIFY(!language->menuAction()->isEnabled());
    QVERIFY(next->toolTip().contains(QStringLiteral("Enchant")));
    setSceneText(w, QStringLiteral("anything goes qqqq"));
    QVERIFY(underlinedWords(w.editor()->document()).isEmpty());
    w.nextMisspelling();
    QVERIFY(selectedText(w).isEmpty());

    useFakeDictionary(w);
    QVERIFY(next->isEnabled());
}

void TestGui::takingASnapshotKeepsTheText()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Snap"), QString()));
    const QString id = w.currentSceneId();
    QCOMPARE(w.snapshotsPanel()->count(), 0);
    setSceneText(w, QStringLiteral("The first version of the scene."));

    answerNextInput(QStringLiteral("First draft"));
    w.takeSnapshot();
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    const QList<Snapshot> list = w.project().snapshots(id);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.first().label, QStringLiteral("First draft"));
    QCOMPARE(diskText(w, list.first()), QStringLiteral("The first version of the scene.\n"));
    QCOMPARE(snapshotRows(w).size(), 1);
    QVERIFY2(snapshotRows(w).first().startsWith(QStringLiteral("First draft | ")), qPrintable(snapshotRows(w).first()));
    QVERIFY2(snapshotRows(w).first().endsWith(QStringLiteral("6 words")), qPrintable(snapshotRows(w).first()));

    answerNextInput(QStringLiteral("Again"));
    w.takeSnapshot();
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("has not changed")),
             qPrintable(w.statusBar()->currentMessage()));

    setSceneText(w, QStringLiteral("A second version, with a few more words."));
    answerNextInput(QString());
    w.takeSnapshot();
    QCOMPARE(w.snapshotsPanel()->count(), 2);
    QVERIFY(snapshotRows(w).at(0).startsWith(QStringLiteral("Untitled snapshot | ")));
    QVERIFY(snapshotRows(w).at(1).startsWith(QStringLiteral("First draft | ")));
    QVERIFY(snapshotRows(w).at(0).endsWith(QStringLiteral("8 words")));

    setSceneText(w, QStringLiteral("Third."));
    answerNextInput(QStringLiteral("Never"), false);
    w.takeSnapshot();
    QCOMPARE(w.snapshotsPanel()->count(), 2);
    QCOMPARE(w.project().snapshots(id).size(), 2);

    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("Third."));
}

void TestGui::snapshotsNeedASceneWithText()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Empty"), QString()));
    const QString id = w.currentSceneId();

    QVERIFY(!w.snapshotCurrentScene(QStringLiteral("nothing")));
    QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("empty")), qPrintable(w.statusBar()->currentMessage()));
    QVERIFY(w.project().snapshots(id).isEmpty());
    QVERIFY(!QFileInfo::exists(QDir(w.project().rootDir).filePath(QStringLiteral("snapshots"))));

    setSceneText(w, QStringLiteral("   \n  "));
    QVERIFY(!w.snapshotCurrentScene(QStringLiteral("blank")));

    w.removeItem(w.tree()->itemForId(id));
    QVERIFY(w.currentSceneId().isEmpty());
    QVERIFY(!w.snapshotCurrentScene(QStringLiteral("none")));
    QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("Open a scene")), qPrintable(w.statusBar()->currentMessage()));
    auto *take = w.snapshotsPanel()->findChild<QPushButton *>(QStringLiteral("takeSnapshotButton"));
    QVERIFY(take && !take->isEnabled());
    auto *heading = w.snapshotsPanel()->findChild<QLabel *>(QStringLiteral("snapshotHeading"));
    QVERIFY2(heading->text().contains(QStringLiteral("Open a scene")), qPrintable(heading->text()));
}

void TestGui::snapshotPanelFollowsTheOpenScene()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Follow"), QString()));
    const QStringList ids = buildTrainStory(w);
    auto *heading = w.snapshotsPanel()->findChild<QLabel *>(QStringLiteral("snapshotHeading"));
    auto *hint = w.snapshotsPanel()->findChild<QLabel *>(QStringLiteral("snapshotHint"));
    auto *list = w.snapshotsPanel()->findChild<QListWidget *>(QStringLiteral("snapshotList"));

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QVERIFY(w.snapshotsPanel()->count() == 0);
    QVERIFY(!hint->isHidden());
    QVERIFY(list->isHidden());
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("Opening")));
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    QVERIFY(hint->isHidden());
    QVERIFY(!list->isHidden());
    const QString name = w.tree()->itemForId(ids.at(0))->text(0);
    QVERIFY2(heading->text().contains(name), qPrintable(heading->text()));

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(1)));
    QCOMPARE(w.snapshotsPanel()->count(), 0);
    QVERIFY(heading->text().contains(w.tree()->itemForId(ids.at(1))->text(0)));
    QVERIFY(!heading->text().contains(name));

    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QCOMPARE(w.snapshotsPanel()->count(), 1);

    w.tree()->itemForId(ids.at(0))->setText(0, QStringLiteral("Overture"));
    QVERIFY2(heading->text().contains(QStringLiteral("Overture")), qPrintable(heading->text()));

    auto *compare = w.snapshotsPanel()->findChild<QPushButton *>(QStringLiteral("compareSnapshotButton"));
    auto *restore = w.snapshotsPanel()->findChild<QPushButton *>(QStringLiteral("restoreSnapshotButton"));
    auto *del = w.snapshotsPanel()->findChild<QPushButton *>(QStringLiteral("deleteSnapshotButton"));
    QVERIFY(!compare->isEnabled() && !restore->isEnabled() && !del->isEnabled());
    w.snapshotsPanel()->select(0);
    QVERIFY(compare->isEnabled() && restore->isEnabled() && del->isEnabled());
    QCOMPARE(w.snapshotsPanel()->selected().label, QStringLiteral("Opening"));
}

void TestGui::compareDialogMarksRemovedAndAddedText()
{
    const QFont font(QStringLiteral("Serif"), 12);
    SnapshotCompareDialog d(QStringLiteral("Scene"), QStringLiteral("“v1” from today"),
                            QStringLiteral("The train left early.\n"), QStringLiteral("The tram left late, and fast.\n"),
                            font);
    QCOMPARE(d.summary(), QStringLiteral("2 changes: 4 words added, 2 words removed."));
    QCOMPARE(d.changeCount(), 2);
    QVERIFY(!d.onlyFormattingDiffers());

    auto *view = d.findChild<QTextEdit *>(QStringLiteral("diffView"));
    QVERIFY(view);
    QCOMPARE(view->toPlainText(), QStringLiteral("The traintram left earlylate, and fast."));
    QStringList struck, underlined, plain;
    for (QTextBlock block = view->document()->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (!fragment.isValid())
                continue;
            if (fragment.charFormat().fontStrikeOut())
                struck << fragment.text();
            else if (fragment.charFormat().fontUnderline())
                underlined << fragment.text();
            else
                plain << fragment.text();
        }
    }
    QCOMPARE(struck, (QStringList{QStringLiteral("train"), QStringLiteral("early")}));
    QCOMPARE(underlined, (QStringList{QStringLiteral("tram"), QStringLiteral("late, and fast")}));
    QCOMPARE(plain.join(QString()), QStringLiteral("The  left ."));

    auto *next = d.findChild<QPushButton *>(QStringLiteral("nextChangeButton"));
    auto *previous = d.findChild<QPushButton *>(QStringLiteral("previousChangeButton"));
    auto *position = d.findChild<QLabel *>(QStringLiteral("changePosition"));
    QCOMPARE(d.currentChange(), -1);
    QVERIFY(next->isEnabled());
    QVERIFY(!previous->isEnabled());
    QTest::mouseClick(next, Qt::LeftButton);
    QCOMPARE(d.currentChange(), 0);
    QCOMPARE(position->text(), QStringLiteral("Change 1 of 2"));
    QCOMPARE(view->textCursor().position(), 4);
    QTest::mouseClick(next, Qt::LeftButton);
    QCOMPARE(d.currentChange(), 1);
    QVERIFY(!next->isEnabled());
    QVERIFY(previous->isEnabled());
    d.goToChange(1);
    QCOMPARE(d.currentChange(), 1);
    QTest::mouseClick(previous, Qt::LeftButton);
    QCOMPARE(d.currentChange(), 0);

    SnapshotCompareDialog same(QStringLiteral("Scene"), QStringLiteral("x"), QStringLiteral("Same words.\n"),
                               QStringLiteral("Same words.\n"), font);
    QCOMPARE(same.changeCount(), 0);
    QVERIFY(!same.onlyFormattingDiffers());
    QVERIFY(same.summary().contains(QStringLiteral("same as this snapshot")));
    QVERIFY(!same.findChild<QPushButton *>(QStringLiteral("nextChangeButton"))->isEnabled());

    SnapshotCompareDialog format(QStringLiteral("Scene"), QStringLiteral("x"), QStringLiteral("Some _word_ here.\n"),
                                 QStringLiteral("Some word here.\n"), font);
    QVERIFY(format.result().identical());
    QVERIFY(format.onlyFormattingDiffers());
    QVERIFY2(format.summary().contains(QStringLiteral("Only bold or italic differs")), qPrintable(format.summary()));

    QCOMPARE(SnapshotCompareDialog::plainText(QStringLiteral("Some _word_ and **more**.\n")),
             QStringLiteral("Some word and more."));
    QCOMPARE(SnapshotCompareDialog::plainText(QStringLiteral("One\\\nTwo\n")), QStringLiteral("One\nTwo"));

    SnapshotCompareDialog one(QStringLiteral("Scene"), QStringLiteral("x"), QStringLiteral("a b\n"), QStringLiteral("a c\n"), font);
    QCOMPARE(one.summary(), QStringLiteral("1 change: 1 word added, 1 word removed."));
}

void TestGui::compareFromThePanelAndRestoreFromTheDialog()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Compare"), QString()));
    setSceneText(w, QStringLiteral("The train left early."));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("v1")));
    setSceneText(w, QStringLiteral("The tram left late."));  // not saved, and compared as it is

    w.snapshotsPanel()->select(0);
    bool inspected = false;
    useNextDialog<SnapshotCompareDialog>(
        [&](SnapshotCompareDialog *d) {
            inspected = true;
            QCOMPARE(d->result().changes, 2);
            QCOMPARE(d->result().wordsAdded, 2);
            QCOMPARE(d->result().wordsRemoved, 2);
            QVERIFY2(d->windowTitle().contains(QStringLiteral("Scene 1")), qPrintable(d->windowTitle()));
        },
        "closeCompareButton");
    clickPanel(w, "compareSnapshotButton");
    QVERIFY(inspected);
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("The tram left late."));
    QCOMPARE(w.snapshotsPanel()->count(), 1);

    answerNextDialog(QMessageBox::Yes);
    useNextDialog<SnapshotCompareDialog>([](SnapshotCompareDialog *) {}, "restoreFromCompareButton");
    clickPanel(w, "compareSnapshotButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("The train left early."));
    QCOMPARE(w.snapshotsPanel()->count(), 2);

    // Double-clicking a row opens the comparison as well. A single click only selects: with
    // desktop settings that open items on one click, "activated" would fire on selection.
    auto *list = w.snapshotsPanel()->findChild<QListWidget *>(QStringLiteral("snapshotList"));
    w.snapshotsPanel()->select(1);
    emit list->itemActivated(list->item(1));
    QCOMPARE(QApplication::activeModalWidget(), nullptr);
    bool opened = false;
    useNextDialog<SnapshotCompareDialog>([&](SnapshotCompareDialog *) { opened = true; }, "closeCompareButton");
    emit list->itemDoubleClicked(list->item(1));
    QVERIFY(opened);
}

void TestGui::restoreBringsBackTheTextAndCanBeUndone()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Restore"), QString()));
    const QString id = w.currentSceneId();

    setSceneText(w, QStringLiteral("She said nothing at all."));
    QTextCursor italic(w.editor()->document());
    italic.setPosition(9);
    italic.setPosition(16, QTextCursor::KeepAnchor);
    QTextCharFormat format;
    format.setFontItalic(true);
    italic.mergeCharFormat(format);
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("v1")));
    const Snapshot v1 = w.project().snapshots(id).first();
    QCOMPARE(diskText(w, v1), QStringLiteral("She said _nothing_ at all.\n"));

    setSceneText(w, QStringLiteral("Entirely different text."));
    QVERIFY(w.saveAll());
    QCOMPARE(w.project().sceneMarkdown.value(id), QStringLiteral("Entirely different text.\n"));

    w.snapshotsPanel()->select(0);
    answerNextDialog(QMessageBox::Yes);
    clickPanel(w, "restoreSnapshotButton");

    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("She said nothing at all."));
    QCOMPARE(MarkdownIO::toMarkdown(w.editor()->document()), QStringLiteral("She said _nothing_ at all.\n"));
    QTextDocument *doc = w.editor()->document();
    QCOMPARE(doc->blockCount(), 1);
    QCOMPARE(doc->begin().blockFormat().lineHeight(), 150.0);
    QCOMPARE(doc->begin().blockFormat().bottomMargin(), 10.0);
    QCOMPARE(w.editor()->textCursor().position(), 0);
    QVERIFY(w.isWindowModified());
    QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("Restored")));

    QCOMPARE(w.snapshotsPanel()->count(), 2);
    const QList<Snapshot> list = w.project().snapshots(id);
    QCOMPARE(list.at(0).label, QStringLiteral("Before restoring “v1”"));
    QCOMPARE(diskText(w, list.at(0)), QStringLiteral("Entirely different text.\n"));
    QCOMPARE(list.at(1).fileName, v1.fileName);
    QCOMPARE(diskText(w, list.at(1)), QStringLiteral("She said _nothing_ at all.\n"));

    w.editor()->undo();
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("Entirely different text."));
    w.editor()->redo();
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("She said nothing at all."));
    QCOMPARE(MarkdownIO::toMarkdown(w.editor()->document()), QStringLiteral("She said _nothing_ at all.\n"));

    QVERIFY(w.saveAll());
    Project onDisk;
    QString error;
    QVERIFY2(Project::load(w.project().rootDir, &onDisk, &error), qPrintable(error));
    QCOMPARE(onDisk.sceneMarkdown.value(id), QStringLiteral("She said _nothing_ at all.\n"));
    QCOMPARE(onDisk.snapshots(id).size(), 2);
}

void TestGui::restoreKeepsWhatItReplaces()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Keep"), QString()));
    const QString id = w.currentSceneId();

    setSceneText(w, QStringLiteral("One."));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("a")));
    setSceneText(w, QStringLiteral("Two two."));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("b")));
    QCOMPARE(w.snapshotsPanel()->count(), 2);

    w.snapshotsPanel()->select(1);
    QCOMPARE(w.snapshotsPanel()->selected().label, QStringLiteral("a"));
    answerNextDialog(QMessageBox::Yes);
    clickPanel(w, "restoreSnapshotButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("One."));
    QCOMPARE(w.snapshotsPanel()->count(), 2);

    setSceneText(w, QStringLiteral("Three."));
    w.snapshotsPanel()->select(0);
    QCOMPARE(w.snapshotsPanel()->selected().label, QStringLiteral("b"));
    answerNextDialog(QMessageBox::Yes);
    clickPanel(w, "restoreSnapshotButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("Two two."));
    QCOMPARE(w.snapshotsPanel()->count(), 3);
    QCOMPARE(w.project().snapshots(id).first().label, QStringLiteral("Before restoring “b”"));
    QCOMPARE(diskText(w, w.project().snapshots(id).first()), QStringLiteral("Three.\n"));

    setSceneText(w, QStringLiteral("Unlabelled words."));
    QVERIFY(w.snapshotCurrentScene(QString()));
    setSceneText(w, QStringLiteral("Five."));
    w.snapshotsPanel()->select(0);
    QVERIFY(w.snapshotsPanel()->selected().label.isEmpty());
    answerNextDialog(QMessageBox::Yes);
    clickPanel(w, "restoreSnapshotButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("Unlabelled words."));
    QCOMPARE(w.project().snapshots(id).first().label, QStringLiteral("Before restore"));

    const int before = w.snapshotsPanel()->count();
    w.snapshotsPanel()->select(0);
    setSceneText(w, QStringLiteral("Unlabelled words."));
    for (int row = 0; row < w.snapshotsPanel()->count(); ++row) {
        w.snapshotsPanel()->select(row);
        if (w.snapshotsPanel()->selected().label.isEmpty() && diskText(w, w.snapshotsPanel()->selected()) == QStringLiteral("Unlabelled words.\n"))
            break;
    }
    answerNextDialog(QMessageBox::Yes);
    clickPanel(w, "restoreSnapshotButton");
    QCOMPARE(w.snapshotsPanel()->count(), before);
    QVERIFY(w.statusBar()->currentMessage().contains(QStringLiteral("already has")));
}

void TestGui::restoreCanBeCancelled()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Cancel"), QString()));
    setSceneText(w, QStringLiteral("Old words."));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("old")));
    setSceneText(w, QStringLiteral("New words."));

    w.snapshotsPanel()->select(0);
    answerNextDialog(QMessageBox::Cancel);
    clickPanel(w, "restoreSnapshotButton");
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("New words."));
    QCOMPARE(w.snapshotsPanel()->count(), 1);
}

void TestGui::deletingASnapshotMovesItToTrash()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Delete"), QString()));
    const QString id = w.currentSceneId();
    setSceneText(w, QStringLiteral("Older text."));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("older")));
    setSceneText(w, QStringLiteral("Newer text."));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("newer")));

    w.snapshotsPanel()->select(1);
    QCOMPARE(w.snapshotsPanel()->selected().label, QStringLiteral("older"));
    answerNextDialog(QMessageBox::No);
    clickPanel(w, "deleteSnapshotButton");
    QCOMPARE(w.snapshotsPanel()->count(), 2);

    answerNextDialog(QMessageBox::Yes);
    clickPanel(w, "deleteSnapshotButton");
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    QCOMPARE(w.project().snapshots(id).size(), 1);
    QCOMPARE(w.project().snapshots(id).first().label, QStringLiteral("newer"));
    QVERIFY(!w.snapshotsPanel()->selected().isValid());

    const QDir trash(QDir(w.project().rootDir).filePath(QStringLiteral(".trash")));
    const QStringList trashed = trash.entryList({QStringLiteral("*snapshot*")}, QDir::Files);
    QCOMPARE(trashed.size(), 1);
    QFile file(trash.filePath(trashed.first()));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(file.readAll()), QStringLiteral("Older text.\n"));
    QCOMPARE(w.editor()->toPlainText(), QStringLiteral("Newer text."));
}

void TestGui::snapshotsSurviveReopeningAndLeaveWithTheirScene()
{
    QTemporaryDir tmp;
    QString root;
    QStringList ids;
    {
        MainWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QVERIFY(w.createProject(tmp.path(), QStringLiteral("Reopen"), QString()));
        ids = buildTrainStory(w);
        w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
        QVERIFY(w.snapshotCurrentScene(QStringLiteral("first scene")));
        w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(2)));
        QVERIFY(w.snapshotCurrentScene(QStringLiteral("third scene")));
        QVERIFY(w.saveAll());
        root = w.project().rootDir;
    }

    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.openProject(root));
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    QCOMPARE(w.snapshotsPanel()->selected().isValid(), false);
    w.snapshotsPanel()->select(0);
    QCOMPARE(w.snapshotsPanel()->selected().label, QStringLiteral("first scene"));
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(1)));
    QCOMPARE(w.snapshotsPanel()->count(), 0);

    w.removeItem(w.tree()->itemForId(ids.at(0)));
    QVERIFY(w.saveAll());
    QVERIFY(!QFileInfo::exists(QDir(root).filePath(QStringLiteral("snapshots/") + ids.at(0))));
    QCOMPARE(w.project().snapshots(ids.at(2)).size(), 1);
    const QDir trash(QDir(root).filePath(QStringLiteral(".trash")));
    QVERIFY(!trash.entryList({QStringLiteral("*") + ids.at(0)}, QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
}

void TestGui::snapshotsDockFollowsFocusMode()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Dock"), QString()));
    auto *codexDock = w.findChild<QDockWidget *>(QStringLiteral("codexDock"));
    auto *snapshotsDock = w.findChild<QDockWidget *>(QStringLiteral("snapshotsDock"));
    QVERIFY(codexDock && snapshotsDock);
    QVERIFY(!snapshotsDock->isHidden());
    QVERIFY(w.tabifiedDockWidgets(codexDock).contains(snapshotsDock));
    QCOMPARE(snapshotsDock->windowTitle(), QStringLiteral("Snapshots"));

    w.setFocusMode(true);
    QVERIFY(snapshotsDock->isHidden());
    QVERIFY(codexDock->isHidden());
    w.setFocusMode(false);
    QVERIFY(!snapshotsDock->isHidden());
    QVERIFY(!codexDock->isHidden());
    QVERIFY(w.tabifiedDockWidgets(codexDock).contains(snapshotsDock));

    snapshotsDock->hide();
    w.setFocusMode(true);
    w.setFocusMode(false);
    QVERIFY(snapshotsDock->isHidden());
    QVERIFY(!codexDock->isHidden());

    snapshotsDock->toggleViewAction()->trigger();
    QVERIFY(!snapshotsDock->isHidden());
}

void TestGui::snapshotMenuCommand()
{
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QAction *action = actionNamed(w, "takeSnapshotAction");
    QVERIFY(action);
    QCOMPARE(action->shortcut(), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_S));
    auto *dock = w.findChild<QDockWidget *>(QStringLiteral("snapshotsDock"));
    QVERIFY(!action->isEnabled());
    QVERIFY(dock && !dock->isEnabled());
    QVERIFY(!w.snapshotCurrentScene(QStringLiteral("x")));

    QTemporaryDir tmp;
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Menu"), QString()));
    QVERIFY(action->isEnabled());
    QVERIFY(dock->isEnabled());
    setSceneText(w, QStringLiteral("Words worth keeping."));
    answerNextInput(QStringLiteral("  Via the menu  "));
    action->trigger();
    QCOMPARE(w.snapshotsPanel()->count(), 1);
    QCOMPARE(w.project().snapshots(w.currentSceneId()).first().label, QStringLiteral("Via the menu"));
}

void TestGui::replaceAllSkipsScenesThatAlreadyHaveThatSnapshot()
{
    QTemporaryDir tmp;
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.createProject(tmp.path(), QStringLiteral("Dup"), QString()));
    const QStringList ids = buildTrainStory(w);
    w.tree()->setCurrentItem(w.tree()->itemForId(ids.at(0)));
    QVERIFY(w.snapshotCurrentScene(QStringLiteral("keep")));

    w.showFindBar();
    w.findBar()->setQuery(QStringLiteral("train"));
    w.findBar()->setReplacement(QStringLiteral("tram"));
    answerNextDialog(QMessageBox::Yes);
    click(w, "replaceManuscriptButton");

    QCOMPARE(w.project().snapshots(ids.at(0)).size(), 1);
    QCOMPARE(w.project().snapshots(ids.at(0)).first().label, QStringLiteral("keep"));
    QCOMPARE(w.project().snapshots(ids.at(2)).size(), 1);
    QCOMPARE(w.project().snapshots(ids.at(2)).first().label, QStringLiteral("Before Replace All: train → tram"));
    QCOMPARE(w.project().sceneMarkdown.value(ids.at(0)), QStringLiteral("The tram left. Another tram came.\n"));
}

void TestGui::aboutDialogDescribesTheApplication()
{
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QAction *about = actionNamed(w, "aboutAction");
    QVERIFY(about);
    QVERIFY(about->isEnabled());

    QString text;
    QString title;
    useNextDialog<AboutDialog>([&](AboutDialog *d) {
        text = d->text();
        title = d->windowTitle();
    });
    about->trigger();

    QCOMPARE(title, QStringLiteral("About Novelist"));
    QVERIFY2(text.startsWith(QStringLiteral("Novelist 1.0")), qPrintable(text.left(40)));
    for (const char *part : {"Writing", "Organizing", "Revising", "Exporting", "Your files", "Good to know",
                             "This installation", "Scene snapshots", "Find and replace", "Spell checking",
                             "EPUB, PDF, DOCX, ODT, HTML, or Markdown", "novel.json", "snapshots/", ".trash/",
                             "Ctrl+Alt+S", "GNU General Public License", "version 3", "FrostclawPlays"})
        QVERIFY2(text.contains(QString::fromLatin1(part)), part);
    QVERIFY(text.contains(QStringLiteral("Qt %1").arg(QString::fromLatin1(qVersion()))));
    QVERIFY(text.contains(QStringLiteral("Spell checking: ")));
    QVERIFY(!text.contains(QStringLiteral("%1")));

    const QString html = AboutDialog::html(QStringLiteral("<b>9</b>"), QStringLiteral("<i>none</i>"));
    QVERIFY(!html.contains(QStringLiteral("<b>9</b>")));
    QVERIFY(html.contains(QStringLiteral("&lt;b&gt;9&lt;/b&gt;")));
    QVERIFY(html.contains(QStringLiteral("&lt;i&gt;none&lt;/i&gt;")));
}

QTEST_MAIN(TestGui)
#include "test_gui.moc"
