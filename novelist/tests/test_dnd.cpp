// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

// Drag and drop in the manuscript tree, driven by a real mouse drag.
//
// Qt's offscreen platform has no drag backend, so this test needs an X11
// session. CTest runs it under xvfb-run, with xdotool moving the pointer. It
// skips itself when started on any other platform.
//
// It exists because of a bug that unit tests of the move logic cannot see: when a
// drop handler does not tell Qt that it moved the data, QAbstractItemView deletes
// the dragged rows after the drag, and the scene vanishes from the tree.

#include <QtTest>

#include <QGuiApplication>
#include <QProcess>
#include <QStandardPaths>

#include "manuscripttree.h"

namespace {

QString shape(ManuscriptTree &tree)
{
    QStringList chapters;
    for (int i = 0; i < tree.topLevelItemCount(); ++i) {
        QStringList scenes;
        for (int j = 0; j < tree.topLevelItem(i)->childCount(); ++j)
            scenes << tree.topLevelItem(i)->child(j)->text(0);
        chapters << tree.topLevelItem(i)->text(0) + QLatin1Char(':') + scenes.join(QLatin1Char(','));
    }
    return chapters.join(QLatin1String(" | "));
}

// Chapter one holds scenes A, B, C; chapter two holds scene D.
void fill(ManuscriptTree &tree)
{
    QList<ChapterNode> chapters(2);
    chapters[0].id = QStringLiteral("c1");
    chapters[0].title = QStringLiteral("Ch1");
    chapters[1].id = QStringLiteral("c2");
    chapters[1].title = QStringLiteral("Ch2");
    for (const char *name : {"A", "B", "C"}) {
        SceneNode scene;
        scene.id = QString::fromLatin1(name);
        scene.title = scene.id;
        chapters[0].scenes << scene;
    }
    SceneNode d;
    d.id = QStringLiteral("D");
    d.title = QStringLiteral("D");
    chapters[1].scenes << d;
    tree.setChapters(chapters, {});
}

int countItems(ManuscriptTree &tree)
{
    int count = tree.topLevelItemCount();
    for (int i = 0; i < tree.topLevelItemCount(); ++i)
        count += tree.topLevelItem(i)->childCount();
    return count;
}

}  // namespace

class TestDnd : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void sceneToOtherChapter();
    void sceneWithinChapter();
    void chapterMove();
    void refusedDropKeepsEverything();

private:
    void drag(ManuscriptTree &tree, QTreeWidgetItem *dragged, const QPoint &viewportTarget);
    QPoint belowCenterOf(ManuscriptTree &tree, QTreeWidgetItem *item) const;
};

void TestDnd::initTestCase()
{
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        QSKIP("Needs an X11 session: run with QT_QPA_PLATFORM=xcb under xvfb-run.");
    if (QStandardPaths::findExecutable(QStringLiteral("xdotool")).isEmpty())
        QSKIP("Needs xdotool to move the pointer.");
}

QPoint TestDnd::belowCenterOf(ManuscriptTree &tree, QTreeWidgetItem *item) const
{
    const QRect rect = tree.visualItemRect(item);
    return rect.center() + QPoint(0, rect.height() / 2 - 2);
}

void TestDnd::drag(ManuscriptTree &tree, QTreeWidgetItem *dragged, const QPoint &viewportTarget)
{
    tree.setCurrentItem(dragged);
    const QPoint from = tree.viewport()->mapToGlobal(tree.visualItemRect(dragged).center());
    const QPoint to = tree.viewport()->mapToGlobal(viewportTarget);
    const int midY = (from.y() + to.y()) / 2;
    auto text = [](int v) { return QString::number(v); };

    QProcess pointer;
    pointer.start(QStringLiteral("xdotool"),
                  {QStringLiteral("mousemove"), text(from.x()), text(from.y()), QStringLiteral("sleep"), QStringLiteral("0.3"),
                   QStringLiteral("mousedown"), QStringLiteral("1"), QStringLiteral("sleep"), QStringLiteral("0.3"),
                   QStringLiteral("mousemove_relative"), QStringLiteral("--"), QStringLiteral("0"), QStringLiteral("6"),
                   QStringLiteral("sleep"), QStringLiteral("0.2"),
                   QStringLiteral("mousemove_relative"), QStringLiteral("--"), QStringLiteral("0"), QStringLiteral("6"),
                   QStringLiteral("sleep"), QStringLiteral("0.2"),
                   QStringLiteral("mousemove"), text(from.x()), text(midY), QStringLiteral("sleep"), QStringLiteral("0.3"),
                   QStringLiteral("mousemove"), text(to.x()), text(to.y()), QStringLiteral("sleep"), QStringLiteral("0.4"),
                   QStringLiteral("mouseup"), QStringLiteral("1")});
    QVERIFY2(pointer.waitForStarted(5000), "xdotool did not start");
    // The drag runs a nested event loop inside this process, so keep processing events.
    QElapsedTimer clock;
    clock.start();
    while (pointer.state() != QProcess::NotRunning && clock.elapsed() < 20000)
        QTest::qWait(50);
    QCOMPARE(pointer.exitStatus(), QProcess::NormalExit);
    QCOMPARE(pointer.exitCode(), 0);
    QTest::qWait(400);
}

void TestDnd::sceneToOtherChapter()
{
    ManuscriptTree tree;
    fill(tree);
    tree.move(20, 20);
    tree.resize(320, 420);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QSignalSpy changed(&tree, &ManuscriptTree::structureChanged);

    QTreeWidgetItem *a = tree.topLevelItem(0)->child(0);
    QTreeWidgetItem *d = tree.topLevelItem(1)->child(0);
    drag(tree, a, belowCenterOf(tree, d));

    QCOMPARE(shape(tree), QStringLiteral("Ch1:B,C | Ch2:D,A"));
    QCOMPARE(countItems(tree), 6);
    QCOMPARE(changed.count(), 1);
}

void TestDnd::sceneWithinChapter()
{
    ManuscriptTree tree;
    fill(tree);
    tree.move(20, 20);
    tree.resize(320, 420);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QSignalSpy changed(&tree, &ManuscriptTree::structureChanged);

    QTreeWidgetItem *a = tree.topLevelItem(0)->child(0);
    QTreeWidgetItem *c = tree.topLevelItem(0)->child(2);
    drag(tree, a, belowCenterOf(tree, c));

    QCOMPARE(shape(tree), QStringLiteral("Ch1:B,C,A | Ch2:D"));
    QCOMPARE(countItems(tree), 6);
    QCOMPARE(changed.count(), 1);
}

void TestDnd::chapterMove()
{
    ManuscriptTree tree;
    fill(tree);
    tree.move(20, 20);
    tree.resize(320, 420);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QSignalSpy changed(&tree, &ManuscriptTree::structureChanged);

    QTreeWidgetItem *chapterOne = tree.topLevelItem(0);
    QTreeWidgetItem *d = tree.topLevelItem(1)->child(0);
    drag(tree, chapterOne, belowCenterOf(tree, d));

    QCOMPARE(shape(tree), QStringLiteral("Ch2:D | Ch1:A,B,C"));
    QCOMPARE(countItems(tree), 6);
    QCOMPARE(changed.count(), 1);
}

void TestDnd::refusedDropKeepsEverything()
{
    ManuscriptTree tree;
    fill(tree);
    tree.move(20, 20);
    tree.resize(320, 420);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QSignalSpy changed(&tree, &ManuscriptTree::structureChanged);

    // A scene cannot become a top-level item, so dropping it above the first
    // chapter is refused. A refused drop must not delete anything either.
    QTreeWidgetItem *a = tree.topLevelItem(0)->child(0);
    const QRect chapterRow = tree.visualItemRect(tree.topLevelItem(0));
    drag(tree, a, chapterRow.center() - QPoint(0, chapterRow.height() / 2 - 2));

    QCOMPARE(shape(tree), QStringLiteral("Ch1:A,B,C | Ch2:D"));
    QCOMPARE(countItems(tree), 6);
    QCOMPARE(changed.count(), 0);
}

QTEST_MAIN(TestDnd)
#include "test_dnd.moc"
