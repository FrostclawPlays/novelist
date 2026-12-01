// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QtTest>

#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>

#include <QRandomGenerator>
#include <QTextCursor>

#include "exporter.h"
#include "markdownio.h"
#include "project.h"

class TestCore : public QObject {
    Q_OBJECT

private slots:
    void wordCount();
    void projectRoundTrip();
    void projectDictionaryRoundTrip();
    void duplicateTitleGetsNewFolder();
    void folderNamesAvoidWindowsDeviceNames();
    void loadRejectsNonProjects();
    void trashedFilesAreMovedNotDeleted();
    void snapshotsAreStoredNewestFirst();
    void snapshotLabelsSurviveAnyCharacters();
    void snapshotsNeverShareAName();
    void snapshotLookupByText();
    void trashedSnapshotsAreMoved();
    void deletingASceneTakesItsSnapshots();
    void foreignFilesInTheSnapshotFolderAreIgnored();
    void trashNeverOverwritesEarlierTrash();
    void markdownRoundTripKeepsEmphasis();
    void markdownWriterOutput();
    void markdownExportEscapesTitles();
    void markdownFallbackIsPerParagraph();
    void markdownEscapesProse();
    void markdownRealisticEmphasis();
    void markdownFuzz();
    void formatFromPath();
    void exportAllFormats();
    void bookStyleIsShared();
    void pdfSpansSeveralPages();
    void pdfKeepsItsMargins();
    void docxPackageIsConsistent();
    void docxCarriesTextAndEmphasis();
    void docxStylesMirrorTheBookStyle();
    void docxLanguageAndFooter();
    void docxDropsCharactersXmlCannotHold();
    void docxZipHoldsExactlyTheParts();

private:
    static Project makeSampleProject(const QString &parent);
    static QString exportLongPdf(const QString &folder, QString *error);
};

Project TestCore::makeSampleProject(const QString &parent)
{
    Project p;
    QString error;
    const bool ok = Project::create(parent, QStringLiteral("Sample & Novel"), QStringLiteral("A. Writer"), &p, &error);
    Q_ASSERT_X(ok, "makeSampleProject", qPrintable(error));
    Q_UNUSED(ok);

    p.sceneMarkdown[p.chapters[0].scenes[0].id] =
        QStringLiteral("It was a *dark* night.\n\nHe said **nothing** at all.\n");

    SceneNode second;
    second.id = Project::newId();
    second.title = QStringLiteral("Scene 2");
    p.chapters[0].scenes.append(second);
    p.sceneMarkdown[second.id] = QStringLiteral("Morning came \\<slowly\\> & quietly.\n");

    ChapterNode chapter2;
    chapter2.id = Project::newId();
    chapter2.title = QStringLiteral("Chapter 2");
    SceneNode third;
    third.id = Project::newId();
    third.title = QStringLiteral("Scene 1");
    chapter2.scenes.append(third);
    p.chapters.append(chapter2);
    p.sceneMarkdown[third.id] = QStringLiteral("A new beginning.\n");
    return p;
}

void TestCore::wordCount()
{
    QCOMPARE(Project::wordCount(QString()), 0);
    QCOMPARE(Project::wordCount(QStringLiteral("Hello, world!")), 2);
    QCOMPARE(Project::wordCount(QStringLiteral("don't stop—believing")), 3);
    QCOMPARE(Project::wordCount(QStringLiteral("**bold** and *italic*")), 3);
    QCOMPARE(Project::wordCount(QStringLiteral("# Heading\n\nText")), 2);
    QCOMPARE(Project::wordCount(QStringLiteral("café naïve über")), 3);
    QCOMPARE(Project::wordCount(QStringLiteral("* * *")), 0);
}

void TestCore::projectRoundTrip()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    Project p = makeSampleProject(tmp.path());
    QVERIFY(p.rootDir.endsWith(QStringLiteral("sample-novel")));

    p.chapters[0].scenes[0].synopsis = QStringLiteral("Opening: colons, \"quotes\"\nand a second line");
    p.language = QStringLiteral("de");
    CodexEntry entry;
    entry.id = Project::newId();
    entry.category = QStringLiteral("Character");
    entry.name = QStringLiteral("Ada");
    entry.body = QStringLiteral("Brave.\n\nSecond paragraph — with unicode ü.");
    p.codex.append(entry);

    QString error;
    QVERIFY2(p.save(&error), qPrintable(error));
    const QString firstSceneFile = QDir(p.rootDir).filePath(Project::sceneFilePath(p.chapters[0].scenes[0].id));
    QVERIFY(QFileInfo::exists(firstSceneFile));
    QVERIFY(QFileInfo::exists(QDir(p.rootDir).filePath(QStringLiteral("novel.json"))));

    Project q;
    QVERIFY2(Project::load(p.rootDir, &q, &error), qPrintable(error));
    QCOMPARE(q.title, p.title);
    QCOMPARE(q.author, p.author);
    QCOMPARE(q.language, QStringLiteral("de"));
    QCOMPARE(q.uid, p.uid);
    QCOMPARE(q.chapters.size(), 2);
    for (int c = 0; c < p.chapters.size(); ++c) {
        QCOMPARE(q.chapters[c].id, p.chapters[c].id);
        QCOMPARE(q.chapters[c].title, p.chapters[c].title);
        QCOMPARE(q.chapters[c].scenes.size(), p.chapters[c].scenes.size());
        for (int s = 0; s < p.chapters[c].scenes.size(); ++s) {
            const SceneNode &a = p.chapters[c].scenes[s];
            const SceneNode &b = q.chapters[c].scenes[s];
            QCOMPARE(b.id, a.id);
            QCOMPARE(b.title, a.title);
            QCOMPARE(b.synopsis, a.synopsis);
            QCOMPARE(q.sceneMarkdown.value(b.id), p.sceneMarkdown.value(a.id));
        }
    }
    QCOMPARE(q.codex.size(), 1);
    QCOMPARE(q.codex[0].name, entry.name);
    QCOMPARE(q.codex[0].category, entry.category);
    QCOMPARE(q.codex[0].body, entry.body);

    const QDateTime before = QFileInfo(firstSceneFile).lastModified();
    QTest::qWait(1100);
    QVERIFY2(q.save(&error), qPrintable(error));
    QCOMPARE(QFileInfo(firstSceneFile).lastModified(), before);
}

void TestCore::projectDictionaryRoundTrip()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QString error;

    // A project without words keeps the manifest it always had.
    QVERIFY2(p.save(&error), qPrintable(error));
    QFile manifest(QDir(p.rootDir).filePath(QStringLiteral("novel.json")));
    QVERIFY(manifest.open(QIODevice::ReadOnly));
    QVERIFY(!manifest.readAll().contains("dictionary"));
    manifest.close();

    p.dictionary = {QStringLiteral("Zarnak"), QStringLiteral("d'Arcy"), QStringLiteral("Ünal")};
    QVERIFY2(p.save(&error), qPrintable(error));
    Project loaded;
    QVERIFY2(Project::load(p.rootDir, &loaded, &error), qPrintable(error));
    QCOMPARE(loaded.dictionary, p.dictionary);

    p.dictionary.clear();
    QVERIFY2(p.save(&error), qPrintable(error));
    QVERIFY(manifest.open(QIODevice::ReadOnly));
    QVERIFY(!manifest.readAll().contains("dictionary"));
    QVERIFY2(Project::load(p.rootDir, &loaded, &error), qPrintable(error));
    QVERIFY(loaded.dictionary.isEmpty());
}

void TestCore::duplicateTitleGetsNewFolder()
{
    QTemporaryDir tmp;
    Project a, b;
    QString error;
    QVERIFY2(Project::create(tmp.path(), QStringLiteral("Same Title"), QString(), &a, &error), qPrintable(error));
    QVERIFY2(Project::create(tmp.path(), QStringLiteral("Same Title"), QString(), &b, &error), qPrintable(error));
    QVERIFY(a.rootDir != b.rootDir);
    QVERIFY(b.rootDir.endsWith(QStringLiteral("same-title-2")));
}

void TestCore::folderNamesAvoidWindowsDeviceNames()
{
    QTemporaryDir tmp;
    const QList<QPair<QString, QString>> cases = {
        {QStringLiteral("Con"), QStringLiteral("novel-con")},   {QStringLiteral("AUX"), QStringLiteral("novel-aux")},
        {QStringLiteral("Nul"), QStringLiteral("novel-nul")},   {QStringLiteral("prn"), QStringLiteral("novel-prn")},
        {QStringLiteral("COM1"), QStringLiteral("novel-com1")}, {QStringLiteral("Lpt9"), QStringLiteral("novel-lpt9")},
        {QStringLiteral("Console"), QStringLiteral("console")}, {QStringLiteral("Com10"), QStringLiteral("com10")},
        {QStringLiteral("Con & Nul"), QStringLiteral("con-nul")},
    };
    for (const auto &entry : cases) {
        Project p;
        QString error;
        QVERIFY2(Project::create(tmp.path(), entry.first, QString(), &p, &error), qPrintable(error));
        QCOMPARE(QFileInfo(p.rootDir).fileName(), entry.second);
    }
}

void TestCore::loadRejectsNonProjects()
{
    QTemporaryDir tmp;
    Project p;
    QString error;
    QVERIFY(!Project::load(tmp.path(), &p, &error));
    QVERIFY(!error.isEmpty());

    QFile manifest(QDir(tmp.path()).filePath(QStringLiteral("novel.json")));
    QVERIFY(manifest.open(QIODevice::WriteOnly));
    manifest.write("{\"format\": \"something-else\"}");
    manifest.close();
    QVERIFY(!Project::load(tmp.path(), &p, &error));

    QVERIFY(manifest.open(QIODevice::WriteOnly | QIODevice::Truncate));
    manifest.write("not json at all");
    manifest.close();
    QVERIFY(!Project::load(tmp.path(), &p, &error));
}

void TestCore::trashedFilesAreMovedNotDeleted()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QString error;
    QVERIFY2(p.save(&error), qPrintable(error));

    const QString doomed = p.chapters[0].scenes[1].id;
    const QString doomedFile = QDir(p.rootDir).filePath(Project::sceneFilePath(doomed));
    QVERIFY(QFileInfo::exists(doomedFile));

    p.chapters[0].scenes.removeAt(1);
    p.trashScene(doomed);
    QVERIFY2(p.save(&error), qPrintable(error));

    QVERIFY(!QFileInfo::exists(doomedFile));
    const QStringList trashed =
        QDir(QDir(p.rootDir).filePath(QStringLiteral(".trash"))).entryList(QDir::Files);
    QCOMPARE(trashed.size(), 1);
    QVERIFY(trashed[0].endsWith(doomed + QStringLiteral(".md")));
    QVERIFY(p.pendingTrash.isEmpty());

    QFile stray(QDir(p.rootDir).filePath(QStringLiteral("manuscript/my-own-notes.md")));
    QVERIFY(stray.open(QIODevice::WriteOnly));
    stray.write("keep me");
    stray.close();
    QVERIFY2(p.save(&error), qPrintable(error));
    QVERIFY(QFileInfo::exists(stray.fileName()));
}

void TestCore::snapshotsAreStoredNewestFirst()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString id = p.chapters[0].scenes[0].id;
    QVERIFY(p.snapshots(id).isEmpty());
    QVERIFY(!QFileInfo::exists(QDir(p.rootDir).filePath(QStringLiteral("snapshots"))));

    QString error;
    Snapshot first;
    const QDateTime before = QDateTime::currentDateTimeUtc();
    QVERIFY2(p.saveSnapshot(id, QStringLiteral("First draft.\n"), QStringLiteral("First draft"), &first, &error),
             qPrintable(error));
    QTest::qWait(5);
    Snapshot second;
    QVERIFY2(p.saveSnapshot(id, QStringLiteral("Second draft.\n"), QString(), &second, &error), qPrintable(error));
    const QDateTime after = QDateTime::currentDateTimeUtc();

    QVERIFY(first.isValid());
    QCOMPARE(first.sceneId, id);
    QCOMPARE(first.label, QStringLiteral("First draft"));
    QCOMPARE(first.time.timeSpec(), Qt::UTC);
    QVERIFY(first.time >= before.addMSecs(-1) && second.time <= after.addMSecs(1));
    QVERIFY(first.time < second.time);

    const QList<Snapshot> list = p.snapshots(id);
    QCOMPARE(list.size(), 2);
    QCOMPARE(list.at(0).fileName, second.fileName);
    QCOMPARE(list.at(1).fileName, first.fileName);
    QCOMPARE(list.at(0).label, QString());
    QCOMPARE(list.at(1).label, QStringLiteral("First draft"));
    QCOMPARE(list.at(1).time, first.time);  // read back from the file name, to the millisecond

    QString text;
    QVERIFY(p.readSnapshot(list.at(1), &text));
    QCOMPARE(text, QStringLiteral("First draft.\n"));
    QVERIFY(p.readSnapshot(list.at(0), &text));
    QCOMPARE(text, QStringLiteral("Second draft.\n"));

    const QString path = QDir(p.rootDir).filePath(QStringLiteral("snapshots/") + id + QLatin1Char('/') + first.fileName);
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(file.readAll()), QStringLiteral("First draft.\n"));
    QVERIFY(first.fileName.endsWith(QStringLiteral("_First draft.md")));

    QVERIFY2(p.save(&error), qPrintable(error));
    QCOMPARE(p.snapshots(id).size(), 2);

    QVERIFY(p.snapshots(p.chapters[0].scenes[1].id).isEmpty());
    QVERIFY(p.snapshots(QString()).isEmpty());
    QVERIFY(p.snapshots(QStringLiteral("../x")).isEmpty());
    Project reopened;
    QVERIFY2(Project::load(p.rootDir, &reopened, &error), qPrintable(error));
    QCOMPARE(reopened.snapshots(id).size(), 2);
}

void TestCore::snapshotLabelsSurviveAnyCharacters()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString id = p.chapters[0].scenes[0].id;
    const QString tricky = QStringLiteral("Act 1/2: \"Before\" the storm? 100% <done> \\ ~ * | café – 雪 🚂");
    QString error;
    Snapshot saved;
    QVERIFY2(p.saveSnapshot(id, QStringLiteral("x"), tricky, &saved, &error), qPrintable(error));
    QCOMPARE(saved.label, tricky);

    for (const QChar c : QStringLiteral("/\\:*?\"<>|"))
        QVERIFY2(!saved.fileName.contains(c), qPrintable(saved.fileName));
    QVERIFY(saved.fileName.toUtf8().size() < 255);
    QVERIFY2(saved.fileName.contains(QStringLiteral("café")), qPrintable(saved.fileName));
    QVERIFY2(saved.fileName.contains(QStringLiteral("100%25")), qPrintable(saved.fileName));

    const QList<Snapshot> list = p.snapshots(id);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.at(0).label, tricky);

    Snapshot tidy;
    QVERIFY(p.saveSnapshot(id, QStringLiteral("x"), QStringLiteral("  two\n lines\t here \x01 "), &tidy, &error));
    QCOMPARE(tidy.label, QStringLiteral("two lines here \x01"));
    QCOMPARE(p.snapshots(id).first().label, QStringLiteral("two lines here \x01"));

    Snapshot blank;
    QVERIFY(p.saveSnapshot(id, QStringLiteral("x"), QStringLiteral("   "), &blank, &error));
    QCOMPARE(blank.label, QString());
    QVERIFY(!blank.fileName.contains(QLatin1Char('_')));

    Snapshot longOne;
    QVERIFY2(p.saveSnapshot(id, QStringLiteral("long"), QString(400, QChar(0x00E9)), &longOne, &error), qPrintable(error));
    QVERIFY(longOne.fileName.toUtf8().size() <= 200);
    QVERIFY(!longOne.label.isEmpty());
    QVERIFY(longOne.label.size() < 400);
    QString text;
    QVERIFY(p.readSnapshot(p.snapshots(id).first(), &text));
    QCOMPARE(text, QStringLiteral("long"));
    Snapshot longEmoji;
    QVERIFY2(p.saveSnapshot(id, QStringLiteral("e"), QString(300, QChar(0x2603)), &longEmoji, &error), qPrintable(error));
    QVERIFY(longEmoji.fileName.toUtf8().size() <= 200);
}

void TestCore::snapshotsNeverShareAName()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString id = p.chapters[0].scenes[0].id;
    QString error;
    QSet<QString> names;
    const int count = 40;  // far more than fit in one millisecond window
    for (int i = 0; i < count; ++i) {
        Snapshot s;
        QVERIFY2(p.saveSnapshot(id, QStringLiteral("version %1\n").arg(i), QStringLiteral("same label"), &s, &error),
                 qPrintable(error));
        QVERIFY2(!names.contains(s.fileName), qPrintable(s.fileName));
        names.insert(s.fileName);
    }
    const QList<Snapshot> list = p.snapshots(id);
    QCOMPARE(list.size(), count);
    for (int i = 0; i < count; ++i) {
        QString text;
        QVERIFY(p.readSnapshot(list.at(i), &text));
        QCOMPARE(text, QStringLiteral("version %1\n").arg(count - 1 - i));
        if (i > 0)
            QVERIFY(list.at(i).time < list.at(i - 1).time);
    }
}

void TestCore::snapshotLookupByText()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString id = p.chapters[0].scenes[0].id;
    QString error;
    Snapshot a, b;
    QVERIFY(p.saveSnapshot(id, QStringLiteral("A\n"), QStringLiteral("a"), &a, &error));
    QVERIFY(p.saveSnapshot(id, QStringLiteral("B\n"), QStringLiteral("b"), &b, &error));

    QCOMPARE(p.snapshotWithText(id, QStringLiteral("B\n"), true).fileName, b.fileName);
    QVERIFY(!p.snapshotWithText(id, QStringLiteral("A\n"), true).isValid());   // only the newest counts
    QCOMPARE(p.snapshotWithText(id, QStringLiteral("A\n"), false).fileName, a.fileName);
    QVERIFY(!p.snapshotWithText(id, QStringLiteral("C\n"), false).isValid());
    QVERIFY(!p.snapshotWithText(QStringLiteral("nothere"), QStringLiteral("A\n"), false).isValid());
    QVERIFY(!p.snapshotWithText(id, QStringLiteral("A"), false).isValid());     // exact match, trailing newline included
}

void TestCore::trashedSnapshotsAreMoved()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString id = p.chapters[0].scenes[0].id;
    const QString other = p.chapters[0].scenes[1].id;
    QString error;
    Snapshot a, b, c;
    QVERIFY(p.saveSnapshot(id, QStringLiteral("A\n"), QStringLiteral("one"), &a, &error));
    QVERIFY(p.saveSnapshot(id, QStringLiteral("B\n"), QStringLiteral("two"), &b, &error));
    QVERIFY(p.saveSnapshot(other, QStringLiteral("C\n"), QStringLiteral("two"), &c, &error));

    QVERIFY(p.trashSnapshot(a));
    QCOMPARE(p.snapshots(id).size(), 1);
    QCOMPARE(p.snapshots(id).first().fileName, b.fileName);
    QString text;
    QVERIFY(!p.readSnapshot(a, &text));

    const QDir trash(QDir(p.rootDir).filePath(QStringLiteral(".trash")));
    QStringList trashed = trash.entryList({QStringLiteral("*snapshot*")}, QDir::Files);
    QCOMPARE(trashed.size(), 1);
    QVERIFY(trashed.first().contains(id));
    QFile file(trash.filePath(trashed.first()));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(file.readAll()), QStringLiteral("A\n"));

    QVERIFY(!p.trashSnapshot(a));
    QVERIFY(!p.trashSnapshot(Snapshot()));

    QVERIFY(p.trashSnapshot(b));
    QVERIFY(!QFileInfo::exists(QDir(p.rootDir).filePath(QStringLiteral("snapshots/") + id)));
    QCOMPARE(p.snapshots(other).size(), 1);

    // Two snapshots that have the same name in different scenes can both be trashed in one second.
    Snapshot d, e;
    QVERIFY(p.saveSnapshot(id, QStringLiteral("D\n"), QStringLiteral("same"), &d, &error));
    QVERIFY(p.saveSnapshot(other, QStringLiteral("E\n"), QStringLiteral("same"), &e, &error));
    QVERIFY(p.trashSnapshot(d));
    QVERIFY(p.trashSnapshot(e));
    QVERIFY(p.snapshots(id).isEmpty());
    QCOMPARE(p.snapshots(other).size(), 1);
    QVERIFY(trash.entryList({QStringLiteral("*snapshot*")}, QDir::Files).size() >= 3);
}

void TestCore::deletingASceneTakesItsSnapshots()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QString error;
    QVERIFY2(p.save(&error), qPrintable(error));
    const QString doomed = p.chapters[0].scenes[1].id;
    const QString kept = p.chapters[0].scenes[0].id;
    Snapshot s1, s2, s3;
    QVERIFY(p.saveSnapshot(doomed, QStringLiteral("old\n"), QStringLiteral("old"), &s1, &error));
    QVERIFY(p.saveSnapshot(doomed, QStringLiteral("older\n"), QString(), &s2, &error));
    QVERIFY(p.saveSnapshot(kept, QStringLiteral("stay\n"), QString(), &s3, &error));

    p.chapters[0].scenes.removeAt(1);
    p.trashScene(doomed);
    QVERIFY2(p.save(&error), qPrintable(error));

    QVERIFY(p.snapshots(doomed).isEmpty());
    QVERIFY(!QFileInfo::exists(QDir(p.rootDir).filePath(QStringLiteral("snapshots/") + doomed)));
    QCOMPARE(p.snapshots(kept).size(), 1);

    const QDir trash(QDir(p.rootDir).filePath(QStringLiteral(".trash")));
    const QStringList folders = trash.entryList({QStringLiteral("*") + doomed}, QDir::Dirs | QDir::NoDotAndDotDot);
    QCOMPARE(folders.size(), 1);
    QCOMPARE(QDir(trash.filePath(folders.first())).entryList({QStringLiteral("*.md")}, QDir::Files).size(), 2);

    const QString plain = p.chapters[0].scenes[0].id;
    QVERIFY(p.snapshots(plain).size() == 1);
    Project q = makeSampleProject(tmp.path());
    QVERIFY2(q.save(&error), qPrintable(error));
    const QString lone = q.chapters[0].scenes[1].id;
    q.chapters[0].scenes.removeAt(1);
    q.trashScene(lone);
    QVERIFY(q.pendingTrash.size() == 1);
}

void TestCore::foreignFilesInTheSnapshotFolderAreIgnored()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString id = p.chapters[0].scenes[0].id;
    QString error;
    Snapshot real;
    QVERIFY(p.saveSnapshot(id, QStringLiteral("real\n"), QStringLiteral("real"), &real, &error));

    const QDir dir(QDir(p.rootDir).filePath(QStringLiteral("snapshots/") + id));
    for (const QString &name : {QStringLiteral("notes.md"), QStringLiteral("20261340-250000-000.md"),
                                QStringLiteral("20261112-153045-123-oops.md"), QStringLiteral("20261112-153045-123.txt")}) {
        QFile f(dir.filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("not a snapshot");
    }
    const QList<Snapshot> list = p.snapshots(id);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.first().fileName, real.fileName);

    QFile named(dir.filePath(QStringLiteral("20261112-153045-123.txt")));
    QVERIFY(named.exists());

    Snapshot escape;
    escape.sceneId = id;
    escape.fileName = QStringLiteral("../../novel.json");
    QString text;
    QVERIFY(!p.readSnapshot(escape, &text));
    QVERIFY(!p.trashSnapshot(escape));
    QVERIFY(QFileInfo::exists(QDir(p.rootDir).filePath(QStringLiteral("novel.json"))));
}

void TestCore::trashNeverOverwritesEarlierTrash()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QString error;
    QVERIFY2(p.save(&error), qPrintable(error));
    const QString relative = QStringLiteral("manuscript/note.md");
    const QDir root(p.rootDir);
    for (const QString &content : {QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three")}) {
        QFile f(root.filePath(relative));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(content.toUtf8());
        f.close();
        p.pendingTrash << relative;
        QVERIFY2(p.save(&error), qPrintable(error));
        QVERIFY(!QFileInfo::exists(root.filePath(relative)));
    }
    const QDir trash(root.filePath(QStringLiteral(".trash")));
    QStringList contents;
    for (const QString &name : trash.entryList({QStringLiteral("*note.md*")}, QDir::Files)) {
        QFile f(trash.filePath(name));
        QVERIFY(f.open(QIODevice::ReadOnly));
        contents << QString::fromUtf8(f.readAll());
    }
    contents.sort();
    QCOMPARE(contents, (QStringList{QStringLiteral("one"), QStringLiteral("three"), QStringLiteral("two")}));
}

void TestCore::markdownRoundTripKeepsEmphasis()
{
    const QString source = QStringLiteral(
        "She said *hello* and **left**.\n\n"
        "Second paragraph with 5 * 3, snake_case, and # not a heading — “quoted”.\n");

    QTextDocument first;
    MarkdownIO::fromMarkdown(&first, source);
    bool simplified = false;
    const QString markdown = MarkdownIO::toMarkdown(&first, &simplified);
    QVERIFY(!simplified);

    QTextDocument second;
    MarkdownIO::fromMarkdown(&second, markdown);
    QCOMPARE(second.toPlainText(), first.toPlainText());

    bool sawItalic = false;
    bool sawBold = false;
    for (QTextBlock block = second.begin(); block.isValid(); block = block.next()) {
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (fragment.text() == QLatin1String("hello") && fragment.charFormat().fontItalic())
                sawItalic = true;
            if (fragment.text() == QLatin1String("left") && fragment.charFormat().fontWeight() >= QFont::DemiBold)
                sawBold = true;
        }
    }
    QVERIFY(sawItalic);
    QVERIFY(sawBold);
}

void TestCore::formatFromPath()
{
    Exporter::Format f;
    QVERIFY(Exporter::formatFromPath(QStringLiteral("/tmp/book.EPUB"), &f));
    QVERIFY(f == Exporter::Format::Epub);
    QVERIFY(Exporter::formatFromPath(QStringLiteral("book.md"), &f));
    QVERIFY(f == Exporter::Format::Markdown);
    QVERIFY(Exporter::formatFromPath(QStringLiteral("book.html"), &f));
    QVERIFY(f == Exporter::Format::Html);
    QVERIFY(Exporter::formatFromPath(QStringLiteral("book.pdf"), &f));
    QVERIFY(f == Exporter::Format::Pdf);
    QVERIFY(Exporter::formatFromPath(QStringLiteral("book.odt"), &f));
    QVERIFY(f == Exporter::Format::Odt);
    QVERIFY(Exporter::formatFromPath(QStringLiteral("book.DOCX"), &f));
    QVERIFY(f == Exporter::Format::Docx);
    QVERIFY(!Exporter::formatFromPath(QStringLiteral("book"), &f));
}

void TestCore::exportAllFormats()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QDir out(tmp.path());
    QString error;

    auto readAll = [&](const QString &name) {
        QFile f(out.filePath(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };

    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Markdown, out.filePath(QStringLiteral("book.md")), &error),
             qPrintable(error));
    const QString md = QString::fromUtf8(readAll(QStringLiteral("book.md")));
    QVERIFY(md.startsWith(QStringLiteral("# Sample & Novel")));
    QVERIFY(md.contains(QStringLiteral("## Chapter 1")));
    QVERIFY(md.contains(QStringLiteral("## Chapter 2")));
    QVERIFY(md.contains(QStringLiteral("* * *")));
    QVERIFY(md.contains(QStringLiteral("A new beginning.")));

    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Html, out.filePath(QStringLiteral("book.html")), &error),
             qPrintable(error));
    const QString html = QString::fromUtf8(readAll(QStringLiteral("book.html")));
    QVERIFY(html.contains(QStringLiteral("<h1 class=\"title\">Sample &amp; Novel</h1>")));
    QVERIFY(html.contains(QStringLiteral("<em>dark</em>")));
    QVERIFY(html.contains(QStringLiteral("<strong>nothing</strong>")));
    QVERIFY(html.contains(QStringLiteral("&lt;slowly&gt; &amp; quietly")));
    QVERIFY(html.contains(QStringLiteral("class=\"scenebreak\"")));
    QVERIFY(html.contains(QStringLiteral("<h2>Chapter 2</h2>")));

    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Pdf, out.filePath(QStringLiteral("book.pdf")), &error),
             qPrintable(error));
    const QByteArray pdf = readAll(QStringLiteral("book.pdf"));
    QVERIFY(pdf.startsWith("%PDF"));
    QVERIFY(pdf.size() > 1000);

    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Docx, out.filePath(QStringLiteral("book.docx")), &error),
             qPrintable(error));
    const QByteArray docx = readAll(QStringLiteral("book.docx"));
    QVERIFY(docx.startsWith("PK\x03\x04"));
    QVERIFY(docx.contains("word/document.xml"));

    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Odt, out.filePath(QStringLiteral("book.odt")), &error),
             qPrintable(error));
    const QByteArray odt = readAll(QStringLiteral("book.odt"));
    QVERIFY(odt.startsWith("PK"));
    QVERIFY(odt.contains("content.xml"));

    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Epub, out.filePath(QStringLiteral("book.epub")), &error),
             qPrintable(error));
    const QByteArray epub = readAll(QStringLiteral("book.epub"));
    QVERIFY(epub.startsWith("PK\x03\x04"));
    // The first entry is "mimetype", stored uncompressed, right after the 30-byte local header.
    QCOMPARE(epub.mid(30, 28), QByteArray("mimetypeapplication/epub+zip"));
    QVERIFY(epub.contains("OEBPS/content.opf"));
    QVERIFY(epub.contains("OEBPS/chapter-001.xhtml"));
    QVERIFY(epub.contains("OEBPS/chapter-002.xhtml"));
    QVERIFY(epub.contains("<dc:title>Sample &amp; Novel</dc:title>"));

    QVERIFY(!Exporter::exportProject(p, Exporter::Format::Markdown,
                                     out.filePath(QStringLiteral("no/such/dir/book.md")), &error));
    QVERIFY(!error.isEmpty());
}

// The EPUB and the HTML file are styled from the same definition as the PDF and the ODT. The
// EPUB's ZIP entries are stored uncompressed, so its style sheet can be read straight from the bytes.
void TestCore::bookStyleIsShared()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QDir out(tmp.path());
    QString error;
    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Html, out.filePath(QStringLiteral("b.html")), &error),
             qPrintable(error));
    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Epub, out.filePath(QStringLiteral("b.epub")), &error),
             qPrintable(error));
    auto readAll = [&](const QString &name) {
        QFile f(out.filePath(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QByteArray html = readAll(QStringLiteral("b.html"));
    const QByteArray epub = readAll(QStringLiteral("b.epub"));

    const QByteArrayList rules = {
        "p { margin: 0; text-indent: 1.5em; }",
        "p.scenebreak { text-align: center; text-indent: 0; margin: 1.5em 0; }",
        "h1.title { text-align: center; font-weight: normal;",
        "h2 { text-align: center; font-weight: normal; font-size: 1.6em;",
        "h2 + p, h3 + p, h4 + p, h5 + p, h6 + p, p.scenebreak + p { text-indent: 0; }",
        "line-height: 1.5;",
    };
    for (const QByteArray &rule : rules) {
        QVERIFY2(html.contains(rule), rule.constData());
        QVERIFY2(epub.contains(rule), rule.constData());
    }
    // Chapters start on a new page in the single HTML file; in the EPUB each chapter is its own file.
    QVERIFY(html.contains("page-break-before: always"));
    QVERIFY(!epub.contains("page-break-before"));
    QVERIFY(html.contains("font-family: Georgia, \"Times New Roman\""));
    QVERIFY(epub.contains("font-family: Georgia, \"Times New Roman\""));
}

// Exports a project whose first scene runs over many pages and returns the path of the PDF, or an
// empty string with the reason in *error.
QString TestCore::exportLongPdf(const QString &folder, QString *error)
{
    Project p = makeSampleProject(folder);
    QString prose;
    // Enough text for more than five pages in any serif face, wide or narrow.
    for (int i = 0; i < 200; ++i)
        prose += QStringLiteral("Paragraph %1 of the long scene. The train slowed as it crossed the frozen river, "
                                "and the windows fogged with the breath of forty sleeping passengers. "
                                "Nothing about the town suggested that anyone had lived there for years, "
                                "although the lamps were lit and the doors stood open.\n\n").arg(i);
    p.sceneMarkdown[p.chapters[0].scenes[0].id] = prose;

    const QString pdfPath = QDir(folder).filePath(QStringLiteral("margins.pdf"));
    return Exporter::exportProject(p, Exporter::Format::Pdf, pdfPath, error) ? pdfPath : QString();
}

// The file itself, read without any helper program: it must look like a PDF and hold several
// pages. Qt writes every page as an uncompressed "/Type /Page" object.
void TestCore::pdfSpansSeveralPages()
{
    QTemporaryDir tmp;
    QString error;
    const QString pdfPath = exportLongPdf(tmp.path(), &error);
    QVERIFY2(!pdfPath.isEmpty(), qPrintable(error));
    QFile file(pdfPath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray bytes = file.readAll();
    QVERIFY2(bytes.startsWith("%PDF-"), "the file starts like a PDF");
    QVERIFY2(bytes.trimmed().endsWith("%%EOF"), "the file ends like a PDF");

    const QRegularExpression pageObject(QStringLiteral("/Type\\s*/Page(?![A-Za-z])"));
    int pages = 0;
    auto it = pageObject.globalMatch(QString::fromLatin1(bytes));
    while (it.hasNext()) {
        it.next();
        ++pages;
    }
    QVERIFY2(pages >= 5, qPrintable(QStringLiteral("the long scene should span several pages, found %1 page objects "
                                                   "in a file of %2 bytes").arg(pages).arg(bytes.size())));
}

// The PDF is laid out by this program, not by QTextDocument::print(), which added a second 2 cm
// margin. Read the position of every word back with pdftotext (poppler) and check it against the
// 25 mm margins. Skipped when pdftotext is not installed.
void TestCore::pdfKeepsItsMargins()
{
    const QString tool = QStandardPaths::findExecutable(QStringLiteral("pdftotext"));
    if (tool.isEmpty())
        QSKIP("pdftotext is not installed");

    QTemporaryDir tmp;
    QString error;
    const QString pdfPath = exportLongPdf(tmp.path(), &error);
    QVERIFY2(!pdfPath.isEmpty(), qPrintable(error));

    QProcess process;
    process.start(tool, {QStringLiteral("-bbox"), pdfPath, QStringLiteral("-")});
    QVERIFY(process.waitForFinished(30000));
    const QString xml = QString::fromUtf8(process.readAllStandardOutput());
    if (!xml.contains(QLatin1String("<page "))) {
        const QString what = QStringLiteral("%1 gave no pages: %2, exit code %3, error output [%4], %5 characters of "
                                            "output starting [%6]")
                                 .arg(tool,
                                      process.exitStatus() == QProcess::NormalExit ? QStringLiteral("ended normally")
                                                                                   : QStringLiteral("crashed"),
                                      QString::number(process.exitCode()),
                                      QString::fromUtf8(process.readAllStandardError()).left(300).simplified(),
                                      QString::number(xml.size()), xml.left(300).simplified());
#ifdef Q_OS_WIN
        // The helper program is not ours on Windows, and pdfSpansSeveralPages checks the file itself.
        QSKIP(qPrintable(what));
#else
        QFAIL(qPrintable(what));
#endif
    }

    const double margin = 25.0 / 25.4 * 72.0;  // 70.87 pt
    const QRegularExpression pageRe(QStringLiteral("<page width=\"([\\d.]+)\" height=\"([\\d.]+)\">(.*?)</page>"),
                                    QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression wordRe(QStringLiteral(
        "<word xMin=\"([\\d.]+)\" yMin=\"([\\d.]+)\" xMax=\"([\\d.]+)\" yMax=\"([\\d.]+)\">([^<]*)</word>"));

    int pages = 0;
    auto it = pageRe.globalMatch(xml);
    while (it.hasNext()) {
        const QRegularExpressionMatch page = it.next();
        ++pages;
        const double width = page.captured(1).toDouble();
        const double height = page.captured(2).toDouble();
        double left = 1e9, right = 0, top = 1e9;
        QString firstWord;
        QStringList numberWords;
        auto words = wordRe.globalMatch(page.captured(3));
        while (words.hasNext()) {
            const QRegularExpressionMatch w = words.next();
            const double y = w.captured(2).toDouble();
            if (y > height - margin) {  // inside the bottom margin: only the page number belongs there
                numberWords << w.captured(5);
                const double center = (w.captured(1).toDouble() + w.captured(3).toDouble()) / 2;
                QVERIFY2(qAbs(center - width / 2) < 3, "page number is centered");
                continue;
            }
            if (firstWord.isEmpty())
                firstWord = w.captured(5);
            left = qMin(left, w.captured(1).toDouble());
            right = qMax(right, w.captured(3).toDouble());
            top = qMin(top, y);
        }
        const QByteArray label = "page " + QByteArray::number(pages);
        if (pages > 1)  // the title page is centered
            QVERIFY2(left >= margin - 1 && left <= margin + 1.5, label);
        QVERIFY2(right <= width - margin + 1, label);
        // Nothing above the top margin. This catches the last line of the previous page being
        // painted again, which a clipped page would hide but leave in the text layer.
        QVERIFY2(top >= margin - 1, label);
        if (pages == 1) {
            QVERIFY2(numberWords.isEmpty(), "the title page has no number");
            QVERIFY2(top > margin + 100 && top < margin + 140, "title sits below the top margin");
        } else {
            QCOMPARE(numberWords, QStringList{QString::number(pages)});
        }
        if (firstWord == QLatin1String("Chapter"))  // a chapter opening: 3 em of space above the heading
            QVERIFY2(top > margin + 50 && top < margin + 65, label);
    }
    QVERIFY2(pages >= 5, qPrintable(QStringLiteral("the long scene should span several pages, found %1").arg(pages)));
}

void TestCore::markdownWriterOutput()
{
    auto write = [](const std::function<void(QTextCursor &)> &fill) {
        QTextDocument doc;
        QTextCursor cursor(&doc);
        fill(cursor);
        bool simplified = false;
        const QString md = MarkdownIO::toMarkdown(&doc, &simplified);
        Q_ASSERT(!simplified);
        return md;
    };
    QTextCharFormat plain;
    QTextCharFormat italic;
    italic.setFontItalic(true);
    QTextCharFormat bold;
    bold.setFontWeight(QFont::Bold);
    QTextCharFormat both = bold;
    both.setFontItalic(true);

    QCOMPARE(write([&](QTextCursor &c) {
                 c.insertText(QStringLiteral("She said"), plain);
                 c.insertText(QStringLiteral(" hello "), italic);
                 c.insertText(QStringLiteral("and "), plain);
                 c.insertText(QStringLiteral("left"), bold);
                 c.insertText(QStringLiteral("."), plain);
             }),
             QStringLiteral("She said _hello_ and **left**.\n"));

    QCOMPARE(write([&](QTextCursor &c) {
                 c.insertText(QStringLiteral("un"), plain);
                 c.insertText(QStringLiteral("believ"), italic);
                 c.insertText(QStringLiteral("able"), plain);
             }),
             QStringLiteral("un*believ*able\n"));

    QCOMPARE(write([&](QTextCursor &c) { c.insertText(QStringLiteral("both"), both); }),
             QStringLiteral("_**both**_\n"));

    QCOMPARE(write([&](QTextCursor &c) {
                 c.insertText(QStringLiteral("One."));
                 c.insertBlock();
                 c.insertBlock();
                 c.insertText(QStringLiteral("Two."));
             }),
             QStringLiteral("One.\n\nTwo.\n"));

    QCOMPARE(write([&](QTextCursor &c) { c.insertText(QStringLiteral("snake_case, R&D, 5 > 3, it's (fine).")); }),
             QStringLiteral("snake_case, R&D, 5 > 3, it's (fine).\n"));
    QCOMPARE(write([&](QTextCursor &c) { c.insertText(QStringLiteral("1984. A year")); }),
             QStringLiteral("1984\\. A year\n"));
    QCOMPARE(write([&](QTextCursor &c) { c.insertText(QStringLiteral("2*3 <b> &amp;")); }),
             QStringLiteral("2\\*3 \\<b> \\&amp;\n"));

    QCOMPARE(write([](QTextCursor &) {}), QString());

    QCOMPARE(write([&](QTextCursor &c) {
                 c.insertText(QStringLiteral("Roses are red"), plain);
                 c.insertText(QString(QChar::LineSeparator), plain);
                 c.insertText(QStringLiteral("violets"), italic);
                 c.insertText(QString(QChar::LineSeparator), plain);
                 c.insertText(QStringLiteral("are blue"), plain);
             }),
             QStringLiteral("Roses are red\\\n*violets*\\\nare blue\n"));
}

void TestCore::markdownExportEscapesTitles()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    p.title = QStringLiteral("Stories <Draft> *one* #");
    p.author = QStringLiteral("R_ & B");
    p.chapters[0].title = QStringLiteral("1. Start_here");

    QString error;
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("titles.md"));
    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Markdown, path, &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString md = QString::fromUtf8(file.readAll());

    QVERIFY(md.startsWith(QStringLiteral("# Stories \\<Draft> \\*one\\* \\#\n")));
    QVERIFY(md.contains(QStringLiteral("## 1. Start_here\n")));

    QTextDocument doc;
    MarkdownIO::fromMarkdown(&doc, md);
    QStringList headings;
    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next())
        if (block.blockFormat().headingLevel() > 0)
            headings << block.text();
    QVERIFY(headings.size() >= 3);
    QCOMPARE(headings.at(0), p.title);
    QCOMPARE(headings.at(1), QStringLiteral("1. Start_here"));
}

void TestCore::markdownFallbackIsPerParagraph()
{
    QTextCharFormat plain;
    QTextCharFormat italic;
    italic.setFontItalic(true);
    QTextDocument doc;
    QTextCursor cursor(&doc);
    // Italic that ends in punctuation and runs straight into a word cannot be
    // written in CommonMark, so this paragraph loses its italic.
    cursor.insertText(QStringLiteral("\"Hi,"), italic);
    cursor.insertText(QStringLiteral("there\""), plain);
    cursor.insertBlock();
    cursor.insertText(QStringLiteral("Then "), plain);
    cursor.insertText(QStringLiteral("this"), italic);

    bool simplified = false;
    const QString md = MarkdownIO::toMarkdown(&doc, &simplified);
    QVERIFY(simplified);
    QCOMPARE(md, QStringLiteral("\"Hi,there\"\n\nThen _this_\n"));

    QTextDocument back;
    MarkdownIO::fromMarkdown(&back, md);
    QCOMPARE(MarkdownIO::storedPlainText(&back), MarkdownIO::storedPlainText(&doc));
}

void TestCore::markdownEscapesProse()
{
    const QStringList cases = {
        QStringLiteral("Morning came <slowly> & quietly."),
        QStringLiteral("5 * 3 = 15, snake_case, #hashtag, [brackets], (parens), a\\backslash"),
        QStringLiteral("~tilde~ and `tick` and ![img](x) and <b>bold</b> and &amp; entity"),
        QStringLiteral("1. Not a list"),
        QStringLiteral("1) Not a list"),
        QStringLiteral("1984. A year"),
        QStringLiteral("- not a bullet"),
        QStringLiteral("-"),
        QStringLiteral("+ plus start"),
        QStringLiteral("# not a heading"),
        QStringLiteral("###### six hashes"),
        QStringLiteral("####### seven hashes"),
        QStringLiteral("> not a quote"),
        QStringLiteral("***"),
        QStringLiteral("---"),
        QStringLiteral("--"),
        QStringLiteral("==="),
        QStringLiteral("* * *"),
        QStringLiteral("- - -"),
        QStringLiteral("___"),
        QStringLiteral("    indented four spaces"),
        QStringLiteral("  two leading spaces"),
        QStringLiteral("tab\tinside"),
        QStringLiteral("nbsp\u00a0here and ellipsis\u2026 and \u201cquotes\u201d \u2014 dash"),
        QStringLiteral("http://example.com and <http://example.com>"),
        QStringLiteral("She said 2*3*4 and _x_ and __y__"),
        QStringLiteral("trailing backslash\\"),
        QStringLiteral("\\* already escaped-looking \\_ text \\\\"),
        QStringLiteral("```fence```"),
        QStringLiteral("~~~"),
        QStringLiteral("&#35; and &copy; and R&D"),
        QStringLiteral("a | b | c"),
        QStringLiteral("[link]: not-a-definition"),
        QStringLiteral("line one\u2028line two after a soft break"),
        QStringLiteral("first\u2028---\u2028third"),
        QStringLiteral("first\u2028===\u2028third"),
        QStringLiteral("first\u2028# not a heading\u2028- not a bullet"),
        QStringLiteral("first\n---\nthird"),
        QStringLiteral("Dialogue\n\u2014 Hello, she said.\n- Hello, he said."),
    };
    for (const QString &text : cases) {
        QTextDocument doc;
        doc.setPlainText(text);  // plain text, so nothing is interpreted as Markdown
        bool simplified = false;
        const QString md = MarkdownIO::toMarkdown(&doc, &simplified);

        QTextDocument back;
        MarkdownIO::fromMarkdown(&back, md);
        const QString note = QStringLiteral("input [%1] markdown [%2] reread [%3]")
                                 .arg(QString(text).replace(QLatin1Char('\n'), QLatin1String("\\n")),
                                      QString(md).replace(QLatin1Char('\n'), QLatin1String("\\n")),
                                      QString(MarkdownIO::storedPlainText(&back)).replace(QLatin1Char('\n'), QLatin1String("\\n")));
        QVERIFY2(!simplified, qPrintable(note));
        QVERIFY2(MarkdownIO::storedPlainText(&back) == MarkdownIO::storedPlainText(&doc), qPrintable(note));
    }

    QTextDocument rule;
    MarkdownIO::fromMarkdown(&rule, QStringLiteral("Before.\n\n* * *\n\nAfter.\n"));
    QVERIFY(MarkdownIO::storedPlainText(&rule).contains(QLatin1String("\x01HR")));
    const QString written = MarkdownIO::toMarkdown(&rule);
    QCOMPARE(written, QStringLiteral("Before.\n\n* * *\n\nAfter.\n"));
}

void TestCore::markdownRealisticEmphasis()
{
    static const QStringList tokens = {
        QStringLiteral("hello"), QStringLiteral("world"), QStringLiteral("Don't"), QStringLiteral("said,"),
        QStringLiteral("\"Quote\""), QStringLiteral("\"Hi,\""), QStringLiteral("(paren)"),
        QStringLiteral("wait—"), QStringLiteral("—what"), QStringLiteral("end."),
        QStringLiteral("fine!"), QStringLiteral("really?"), QStringLiteral("..."), QStringLiteral("…"),
        QStringLiteral("“Curly”"), QStringLiteral("it’s"), QStringLiteral("O'Brien"),
        QStringLiteral("3.5"), QStringLiteral("A&B"), QStringLiteral("snake_case"), QStringLiteral("50%"),
        QStringLiteral("#1"), QStringLiteral("-ish"), QStringLiteral("well-known"), QStringLiteral("étude"),
        QStringLiteral("中文"), QStringLiteral("a"), QStringLiteral("I"), QStringLiteral("—"),
        QStringLiteral("*"), QStringLiteral("_"), QStringLiteral("<3"), QStringLiteral("[sic]"),
        QStringLiteral("1."), QStringLiteral("-"), QStringLiteral("+"), QStringLiteral(">"),
        QStringLiteral("="), QStringLiteral("$5"), QStringLiteral("e.g."), QStringLiteral("Mr."),
    };
    QRandomGenerator rng(777);
    for (int n = 0; n < 3000; ++n) {
        const int count = 3 + int(rng.bounded(8));
        QStringList words;
        for (int i = 0; i < count; ++i)
            words << tokens.at(int(rng.bounded(tokens.size())));
        const QString text = words.join(QLatin1Char(' '));

        const int first = int(rng.bounded(count));
        const int last = first + int(rng.bounded(count - first));
        int begin = 0;
        for (int i = 0; i < first; ++i)
            begin += words.at(i).size() + 1;
        int end = begin;
        for (int i = first; i <= last; ++i)
            end += words.at(i).size() + (i < last ? 1 : 0);
        if (rng.bounded(2) && end < text.size())
            ++end;  // the selection often takes the following space along

        QTextCharFormat format;
        const int kind = int(rng.bounded(3));
        if (kind != 1)
            format.setFontWeight(QFont::Bold);
        if (kind != 0)
            format.setFontItalic(true);

        // insertText without a format reuses the previous run's format, so the
        // plain parts must say they are plain.
        const QTextCharFormat plain;
        QTextDocument doc;
        QTextCursor cursor(&doc);
        cursor.insertText(text.left(begin), plain);
        cursor.insertText(text.mid(begin, end - begin), format);
        cursor.insertText(text.mid(end), plain);

        bool simplified = false;
        const QString md = MarkdownIO::toMarkdown(&doc, &simplified);
        const QString note = QStringLiteral("text [%1] emphasis [%2,%3) markdown [%4]")
                                 .arg(text).arg(begin).arg(end).arg(md);
        QVERIFY2(!simplified, qPrintable(note));
        QTextDocument back;
        MarkdownIO::fromMarkdown(&back, md);
        QVERIFY2(MarkdownIO::storedPlainText(&back) == MarkdownIO::storedPlainText(&doc), qPrintable(note));
    }
}

void TestCore::markdownFuzz()
{
    static const QStringList atoms = {
        QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("Zed"), QStringLiteral(" "),
        QStringLiteral("  "), QStringLiteral("1"), QStringLiteral("."), QStringLiteral(")"),
        QStringLiteral("-"), QStringLiteral("+"), QStringLiteral("="), QStringLiteral("#"),
        QStringLiteral(">"), QStringLiteral("*"), QStringLiteral("_"), QStringLiteral("`"),
        QStringLiteral("~"), QStringLiteral("["), QStringLiteral("]"), QStringLiteral("("),
        QStringLiteral("<"), QStringLiteral("&"), QStringLiteral("&amp;"), QStringLiteral(";"),
        QStringLiteral("\\"), QStringLiteral("!"), QStringLiteral("|"), QStringLiteral("\""),
        QStringLiteral("'"), QStringLiteral("\u2014"), QStringLiteral("\u2026"), QStringLiteral("\t"),
        QStringLiteral("\u00a0"), QStringLiteral("\u2028"), QStringLiteral("x_y"), QStringLiteral("2*3"),
        QStringLiteral("---"), QStringLiteral("***"), QStringLiteral("1. "), QStringLiteral("- "),
        QStringLiteral("# "), QStringLiteral("> "), QStringLiteral("\u00e9"), QStringLiteral("\u4e2d"),
    };

    QRandomGenerator rng(20261108);
    const int iterations = 5000;
    int simplifiedCount = 0;
    for (int n = 0; n < iterations; ++n) {
        QTextDocument doc;
        QTextCursor cursor(&doc);
        const int pieces = 1 + int(rng.bounded(12));
        for (int p = 0; p < pieces; ++p) {
            if (rng.bounded(10) == 0) {
                cursor.insertBlock();
                continue;
            }
            QTextCharFormat format;
            if (rng.bounded(4) == 0)
                format.setFontWeight(QFont::Bold);
            if (rng.bounded(4) == 0)
                format.setFontItalic(true);
            QString text;
            const int length = 1 + int(rng.bounded(4));
            for (int i = 0; i < length; ++i)
                text += atoms.at(int(rng.bounded(atoms.size())));
            cursor.insertText(text, format);
        }

        bool simplified = false;
        const QString md = MarkdownIO::toMarkdown(&doc, &simplified);
        QTextDocument back;
        MarkdownIO::fromMarkdown(&back, md);
        const bool same = MarkdownIO::storedPlainText(&back) == MarkdownIO::storedPlainText(&doc);
        QVERIFY2(same, qPrintable(QStringLiteral("iteration %1, markdown [%2], original [%3]")
                                      .arg(n)
                                      .arg(QString(md).replace(QLatin1Char('\n'), QLatin1String("\\n")))
                                      .arg(QString(MarkdownIO::storedPlainText(&doc)).replace(QLatin1Char('\n'), QLatin1String("\\n")))));
        if (simplified)
            ++simplifiedCount;
    }
    qInfo() << "markdownFuzz: documents that needed the plain fallback:" << simplifiedCount << "of" << iterations;
}

namespace {

QHash<QString, QByteArray> docxPartMap(const Project &project)
{
    QHash<QString, QByteArray> map;
    for (const auto &part : Exporter::docxParts(project))
        map.insert(part.first, part.second);
    return map;
}

QString wellFormedProblem(const QByteArray &xml)
{
    QXmlStreamReader reader(xml);
    while (!reader.atEnd())
        reader.readNext();
    return reader.hasError() ? reader.errorString() : QString();
}

QString styleXml(const QString &styles, const QString &id)
{
    const QRegularExpression re(QStringLiteral("<w:style [^>]*w:styleId=\"%1\".*?</w:style>").arg(id),
                                QRegularExpression::DotMatchesEverythingOption);
    return re.match(styles).captured(0);
}

quint32 crc32Of(const QByteArray &data)
{
    quint32 crc = 0xFFFFFFFFu;
    for (char byte : data) {
        crc ^= static_cast<quint8>(byte);
        for (int i = 0; i < 8; ++i)
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
    }
    return ~crc;
}

quint32 adler32Of(const QByteArray &data)
{
    quint32 a = 1, b = 0;
    for (char byte : data) {
        a = (a + static_cast<quint8>(byte)) % 65521u;
        b = (b + a) % 65521u;
    }
    return (b << 16) | a;
}

quint16 le16(const QByteArray &d, int at) { return quint16(quint8(d[at]) | (quint8(d[at + 1]) << 8)); }
quint32 le32(const QByteArray &d, int at) { return quint32(le16(d, at)) | (quint32(le16(d, at + 2)) << 16); }

}  // namespace

void TestCore::docxPackageIsConsistent()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QHash<QString, QByteArray> parts = docxPartMap(p);
    QVERIFY(parts.contains(QStringLiteral("[Content_Types].xml")));
    QVERIFY(parts.contains(QStringLiteral("word/document.xml")));

    for (auto it = parts.begin(); it != parts.end(); ++it)
        QVERIFY2(wellFormedProblem(it.value()).isEmpty(), qPrintable(it.key() + ": " + wellFormedProblem(it.value())));

    const QString types = QString::fromUtf8(parts.value(QStringLiteral("[Content_Types].xml")));
    for (auto it = parts.begin(); it != parts.end(); ++it) {
        if (it.key() == QLatin1String("[Content_Types].xml"))
            continue;
        const bool listed = types.contains(QStringLiteral("PartName=\"/%1\"").arg(it.key()))
            || (it.key().endsWith(QLatin1String(".rels")) && types.contains(QLatin1String("Extension=\"rels\"")));
        QVERIFY2(listed, qPrintable(it.key()));
    }
    static const QRegularExpression partName(QStringLiteral("PartName=\"/([^\"]+)\""));
    auto matches = partName.globalMatch(types);
    while (matches.hasNext())
        QVERIFY2(parts.contains(matches.next().captured(1)), "content type for a missing part");

    const QString rels = QString::fromUtf8(parts.value(QStringLiteral("word/_rels/document.xml.rels")));
    static const QRegularExpression relationship(QStringLiteral("Id=\"([^\"]+)\"[^>]*Target=\"([^\"]+)\""));
    QStringList ids;
    auto relMatches = relationship.globalMatch(rels);
    while (relMatches.hasNext()) {
        const auto m = relMatches.next();
        ids << m.captured(1);
        QVERIFY2(parts.contains(QStringLiteral("word/") + m.captured(2)), qPrintable(m.captured(2)));
    }
    const QString document = QString::fromUtf8(parts.value(QStringLiteral("word/document.xml")));
    static const QRegularExpression usedId(QStringLiteral("r:id=\"([^\"]+)\""));
    auto used = usedId.globalMatch(document);
    int count = 0;
    while (used.hasNext()) {
        QVERIFY(ids.contains(used.next().captured(1)));
        ++count;
    }
    QCOMPARE(count, 2);
    const QString rootRels = QString::fromUtf8(parts.value(QStringLiteral("_rels/.rels")));
    QVERIFY(rootRels.contains(QStringLiteral("Target=\"word/document.xml\"")));
    QVERIFY(parts.contains(QStringLiteral("docProps/core.xml")));

    const QString styles = QString::fromUtf8(parts.value(QStringLiteral("word/styles.xml")));
    static const QRegularExpression usedStyle(QStringLiteral("<w:pStyle w:val=\"([^\"]+)\""));
    for (const QString &xml : {document, QString::fromUtf8(parts.value(QStringLiteral("word/footer1.xml"))),
                               QString::fromUtf8(parts.value(QStringLiteral("word/footer2.xml")))}) {
        auto styleMatches = usedStyle.globalMatch(xml);
        while (styleMatches.hasNext()) {
            const QString id = styleMatches.next().captured(1);
            QVERIFY2(!styleXml(styles, id).isEmpty(), qPrintable(id));
        }
    }
    static const QRegularExpression linked(QStringLiteral("<w:(?:basedOn|next) w:val=\"([^\"]+)\""));
    auto links = linked.globalMatch(styles);
    while (links.hasNext()) {
        const QString id = links.next().captured(1);
        QVERIFY2(!styleXml(styles, id).isEmpty(), qPrintable(id));
    }
}

void TestCore::docxCarriesTextAndEmphasis()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QString document = QString::fromUtf8(docxPartMap(p).value(QStringLiteral("word/document.xml")));
    auto text = [](const QString &t) { return QStringLiteral("<w:r><w:t xml:space=\"preserve\">%1</w:t></w:r>").arg(t); };
    auto styled = [&](const QString &style, const QString &t) {
        return QStringLiteral("<w:p><w:pPr><w:pStyle w:val=\"%1\"/></w:pPr>%2").arg(style, text(t));
    };

    QVERIFY(document.contains(styled(QStringLiteral("Title"), QStringLiteral("Sample &amp; Novel"))));
    QVERIFY(document.contains(styled(QStringLiteral("Author"), QStringLiteral("A. Writer"))));
    QVERIFY(document.contains(styled(QStringLiteral("Heading1"), QStringLiteral("Chapter 1"))));
    QVERIFY(document.contains(styled(QStringLiteral("Heading1"), QStringLiteral("Chapter 2"))));

    QVERIFY(document.contains(QStringLiteral("<w:r><w:rPr><w:i/><w:iCs/></w:rPr><w:t xml:space=\"preserve\">dark</w:t></w:r>")));
    QVERIFY(document.contains(QStringLiteral("<w:r><w:rPr><w:b/><w:bCs/></w:rPr><w:t xml:space=\"preserve\">nothing</w:t></w:r>")));
    QVERIFY(document.contains(QStringLiteral("&lt;slowly&gt; &amp; quietly")));

    QVERIFY(document.contains(QStringLiteral("Chapter 1</w:t></w:r></w:p><w:p><w:pPr><w:pStyle w:val=\"FirstParagraph\"/>")));
    QVERIFY(document.contains(QStringLiteral("<w:pStyle w:val=\"Normal\"/></w:pPr><w:r><w:t xml:space=\"preserve\">He said </w:t>")));
    QVERIFY(document.contains(styled(QStringLiteral("SceneBreak"), QStringLiteral("* * *"))
                              + QStringLiteral("</w:p><w:p><w:pPr><w:pStyle w:val=\"FirstParagraph\"/>")));

    const QList<qsizetype> at = {document.indexOf(QStringLiteral("Sample &amp; Novel")), document.indexOf(QStringLiteral("A. Writer")),
                           document.indexOf(QStringLiteral("Chapter 1")), document.indexOf(QStringLiteral("* * *")),
                           document.indexOf(QStringLiteral("Chapter 2")), document.indexOf(QStringLiteral("A new beginning."))};
    for (int i = 0; i < at.size(); ++i) {
        QVERIFY2(at.at(i) >= 0, qPrintable(QString::number(i)));
        if (i > 0)
            QVERIFY2(at.at(i) > at.at(i - 1), qPrintable(QString::number(i)));
    }

    QVERIFY(document.contains(QStringLiteral("<w:pgSz w:w=\"11906\" w:h=\"16838\"/>")));
    QVERIFY(document.contains(QStringLiteral("w:top=\"1417\" w:right=\"1417\" w:bottom=\"1417\" w:left=\"1417\"")));
    QVERIFY(document.contains(QStringLiteral("<w:titlePg/>")));

    const QString sceneId = p.chapters[0].scenes[0].id;
    p.sceneMarkdown[sceneId] = QStringLiteral("## Inside\n\nOne\ttwo\\\nthree **and** four\n");
    const QString again = QString::fromUtf8(docxPartMap(p).value(QStringLiteral("word/document.xml")));
    QVERIFY(again.contains(styled(QStringLiteral("Heading3"), QStringLiteral("Inside"))));
    QVERIFY(again.contains(QStringLiteral("<w:t xml:space=\"preserve\">One</w:t><w:tab/><w:t xml:space=\"preserve\">two</w:t><w:br/><w:t xml:space=\"preserve\">three </w:t>")));

    p.author.clear();
    p.chapters[1].scenes.clear();
    const QString bare = QString::fromUtf8(docxPartMap(p).value(QStringLiteral("word/document.xml")));
    QVERIFY(!bare.contains(QStringLiteral("w:val=\"Author\"")));
    QVERIFY(bare.contains(styled(QStringLiteral("Heading1"), QStringLiteral("Chapter 2")) + QStringLiteral("</w:p><w:sectPr>")));
}

void TestCore::docxStylesMirrorTheBookStyle()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    const QHash<QString, QByteArray> parts = docxPartMap(p);
    const QString styles = QString::fromUtf8(parts.value(QStringLiteral("word/styles.xml")));

    QVERIFY(styles.contains(QStringLiteral("<w:rFonts w:ascii=\"Georgia\" w:hAnsi=\"Georgia\"")));
    QVERIFY(styles.contains(QStringLiteral("<w:sz w:val=\"24\"/>")));
    QVERIFY(styles.contains(QStringLiteral("<w:spacing w:before=\"0\" w:after=\"0\" w:line=\"360\" w:lineRule=\"atLeast\"/>")));

    QVERIFY(styleXml(styles, QStringLiteral("Normal")).contains(QStringLiteral("<w:ind w:firstLine=\"360\"/>")));
    QVERIFY(styleXml(styles, QStringLiteral("FirstParagraph")).contains(QStringLiteral("<w:ind w:firstLine=\"0\"/>")));

    const QString title = styleXml(styles, QStringLiteral("Title"));
    QVERIFY2(title.contains(QStringLiteral("w:before=\"2400\"")), qPrintable(title));
    QVERIFY(title.contains(QStringLiteral("w:line=\"720\"")));
    QVERIFY(title.contains(QStringLiteral("<w:jc w:val=\"center\"/>")));
    QVERIFY(title.contains(QStringLiteral("<w:sz w:val=\"60\"/>")));
    QVERIFY(title.contains(QStringLiteral("<w:b w:val=\"0\"/>")));

    const QString chapter = styleXml(styles, QStringLiteral("Heading1"));
    QVERIFY2(chapter.contains(QStringLiteral("w:before=\"1152\" w:after=\"768\"")), qPrintable(chapter));
    QVERIFY(chapter.contains(QStringLiteral("<w:pageBreakBefore/>")));
    QVERIFY(chapter.contains(QStringLiteral("<w:outlineLvl w:val=\"0\"/>")));
    QVERIFY(chapter.contains(QStringLiteral("<w:sz w:val=\"38\"/>")));
    QVERIFY(chapter.contains(QStringLiteral("<w:jc w:val=\"center\"/>")));

    for (const char *id : {"Heading2", "Heading3", "Heading4"}) {
        const QString sub = styleXml(styles, QString::fromLatin1(id));
        QVERIFY2(!sub.isEmpty(), id);
        QVERIFY(sub.contains(QStringLiteral("w:before=\"432\" w:after=\"144\"")));
        QVERIFY(sub.contains(QStringLiteral("<w:b/>")));
        QVERIFY(!sub.contains(QStringLiteral("pageBreakBefore")));
    }

    const QString scene = styleXml(styles, QStringLiteral("SceneBreak"));
    QVERIFY(scene.contains(QStringLiteral("w:before=\"360\" w:after=\"360\"")));
    QVERIFY(scene.contains(QStringLiteral("<w:jc w:val=\"center\"/>")));

    // The settings keep the mode in which LibreOffice applies the space above a chapter title.
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("word/settings.xml"))).contains(QStringLiteral("w:name=\"compatibilityMode\"")));
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("word/settings.xml"))).contains(QStringLiteral("w:val=\"14\"")));
}

void TestCore::docxLanguageAndFooter()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    p.language = QStringLiteral("en_GB");
    QHash<QString, QByteArray> parts = docxPartMap(p);
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("word/styles.xml"))).contains(QStringLiteral("<w:lang w:val=\"en-GB\"/>")));
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("docProps/core.xml"))).contains(QStringLiteral("<dc:language>en-GB</dc:language>")));
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("docProps/core.xml"))).contains(QStringLiteral("<dc:title>Sample &amp; Novel</dc:title>")));
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("docProps/core.xml"))).contains(QStringLiteral("<dc:creator>A. Writer</dc:creator>")));

    p.language = QStringLiteral("\"><bad");
    parts = docxPartMap(p);
    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("word/styles.xml"))).contains(QStringLiteral("<w:lang w:val=\"en\"/>")));
    for (auto it = parts.begin(); it != parts.end(); ++it)
        QVERIFY2(wellFormedProblem(it.value()).isEmpty(), qPrintable(it.key()));

    QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("word/footer1.xml"))).contains(QStringLiteral("w:instr=\" PAGE \"")));
    QVERIFY(!QString::fromUtf8(parts.value(QStringLiteral("word/footer2.xml"))).contains(QStringLiteral("PAGE")));
}

void TestCore::docxDropsCharactersXmlCannotHold()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    p.title = QStringLiteral("Title") + QChar(0x02) + QStringLiteral("Here") + QChar(0xD800);  // control and lone surrogate
    p.chapters[0].title = QStringLiteral("Chapter") + QChar(0x0B) + QStringLiteral("One");
    p.sceneMarkdown[p.chapters[0].scenes[0].id] =
        QStringLiteral("Bell") + QChar(0x01) + QStringLiteral(" rang \U0001F600 and ") + QChar(0xFFFE) + QStringLiteral("stopped.\n");

    const QHash<QString, QByteArray> parts = docxPartMap(p);
    for (auto it = parts.begin(); it != parts.end(); ++it)
        QVERIFY2(wellFormedProblem(it.value()).isEmpty(), qPrintable(it.key() + ": " + wellFormedProblem(it.value())));
    const QString document = QString::fromUtf8(parts.value(QStringLiteral("word/document.xml")));
    QVERIFY(document.contains(QStringLiteral("TitleHere")));
    QVERIFY(document.contains(QStringLiteral("ChapterOne")));
    QVERIFY(document.contains(QStringLiteral("Bell rang \U0001F600 and stopped.")));

    // The same text goes into the HTML and the EPUB, which an XML parser would also reject.
    QString error;
    const QString html = QDir(tmp.path()).filePath(QStringLiteral("x.html"));
    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Html, html, &error), qPrintable(error));
    QFile f(html);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray bytes = f.readAll();
    QVERIFY(!bytes.contains('\x01'));
    QVERIFY(!bytes.contains('\x02'));
    QVERIFY(!bytes.contains('\x0b'));
    QVERIFY(bytes.contains("Bell rang"));
}

void TestCore::docxZipHoldsExactlyTheParts()
{
    QTemporaryDir tmp;
    Project p = makeSampleProject(tmp.path());
    QString long1;
    for (int i = 0; i < 200; ++i)
        long1 += QStringLiteral("Paragraph %1 of a *long* scene, with **plenty** of words to repeat, repeat, repeat.\n\n").arg(i);
    p.sceneMarkdown[p.chapters[0].scenes[0].id] = long1;

    const QString path = QDir(tmp.path()).filePath(QStringLiteral("book.docx"));
    QString error;
    QVERIFY2(Exporter::exportProject(p, Exporter::Format::Docx, path, &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray zip = file.readAll();
    const QHash<QString, QByteArray> parts = docxPartMap(p);

    const int eocd = zip.lastIndexOf(QByteArray("PK\x05\x06"));
    QVERIFY(eocd >= 0);
    const int entries = le16(zip, eocd + 10);
    QCOMPARE(entries, int(parts.size()));
    int at = int(le32(zip, eocd + 16));

    QStringList names;
    int compressed = 0;
    for (int i = 0; i < entries; ++i) {
        QCOMPARE(le32(zip, at), 0x02014B50u);
        const quint16 method = le16(zip, at + 10);
        const quint32 crc = le32(zip, at + 16);
        const quint32 packed = le32(zip, at + 20);
        const quint32 size = le32(zip, at + 24);
        const int nameLength = le16(zip, at + 28);
        const int extraLength = le16(zip, at + 30);
        const int commentLength = le16(zip, at + 32);
        const int local = int(le32(zip, at + 42));
        const QString name = QString::fromUtf8(zip.mid(at + 46, nameLength));
        names << name;
        at += 46 + nameLength + extraLength + commentLength;

        QVERIFY2(parts.contains(name), qPrintable(name));
        const QByteArray expected = parts.value(name);
        QCOMPARE(size, quint32(expected.size()));

        QCOMPARE(le32(zip, local), 0x04034B50u);
        QCOMPARE(le16(zip, local + 8), method);
        QCOMPARE(le32(zip, local + 14), crc);
        const int dataStart = local + 30 + le16(zip, local + 26) + le16(zip, local + 28);
        const QByteArray payload = zip.mid(dataStart, int(packed));
        QCOMPARE(payload.size(), int(packed));

        QByteArray unpacked;
        if (method == 0) {
            unpacked = payload;
        } else {
            QCOMPARE(method, quint16(8));
            ++compressed;
            // qUncompress reads a zlib stream behind a 4-byte length: add what the raw stream lacks.
            QByteArray wrapped;
            for (int shift = 24; shift >= 0; shift -= 8)
                wrapped.append(char((size >> shift) & 0xFF));
            wrapped.append("\x78\x9c");
            wrapped.append(payload);
            const quint32 adler = adler32Of(expected);
            for (int shift = 24; shift >= 0; shift -= 8)
                wrapped.append(char((adler >> shift) & 0xFF));
            unpacked = qUncompress(wrapped);
        }
        if (name != QLatin1String("docProps/core.xml"))  // it holds the time of each export
            QCOMPARE(unpacked, expected);
        QCOMPARE(crc32Of(unpacked), crc);
    }
    QCOMPARE(names.first(), QStringLiteral("[Content_Types].xml"));
    QVERIFY(compressed >= 1);
    qint64 total = 0;
    for (const QByteArray &part : parts)
        total += part.size();
    QVERIFY2(zip.size() < total / 2, qPrintable(QString::number(zip.size()) + " vs " + QString::number(total)));
}

QTEST_MAIN(TestCore)
#include "test_core.moc"
