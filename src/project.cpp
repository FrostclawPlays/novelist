// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "project.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <QUuid>

namespace {

const QString kManifestName = QStringLiteral("novel.json");
const QString kFormatName = QStringLiteral("novelist-project");
const int kFormatVersion = 1;

QString slugify(const QString &text)
{
    QString s = text.normalized(QString::NormalizationForm_D);
    s.remove(QRegularExpression(QStringLiteral("\\p{M}")));
    s = s.toLower();
    s.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    s.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (s.isEmpty())
        return QStringLiteral("novel");
    // Windows cannot create a file or folder with the name of a device (con, nul, com1, ...),
    // and a project folder is meant to be copied between systems.
    static const QRegularExpression reserved(QStringLiteral("^(con|prn|aux|nul|com[0-9]|lpt[0-9])$"));
    return reserved.match(s).hasMatch() ? QStringLiteral("novel-") + s : s;
}

bool readText(const QString &path, QString *out)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    *out = QString::fromUtf8(f.readAll());
    return true;
}

// Skips the write when the file already holds the same bytes, so unchanged
// scenes keep their timestamps (friendly to git and to SSD wear).
bool writeText(const QString &path, const QString &text, QString *error)
{
    const QByteArray bytes = text.toUtf8();
    {
        QFile existing(path);
        if (existing.open(QIODevice::ReadOnly) && existing.readAll() == bytes)
            return true;
    }
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
        if (error)
            *error = QObject::tr("Could not write %1: %2").arg(path, f.errorString());
        return false;
    }
    return true;
}

// Moves a file or folder into .trash/ as "<time>-<name>". An earlier item with the same name is
// never replaced: the new one gets a number instead.
bool moveToTrash(const QDir &root, const QString &relativePath, const QString &name = QString())
{
    const QString source = root.filePath(relativePath);
    if (!QFileInfo::exists(source))
        return false;
    root.mkpath(QStringLiteral(".trash"));
    const QString stamp = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString base = stamp + QLatin1Char('-') + (name.isEmpty() ? QFileInfo(relativePath).fileName() : name);
    QString target = root.filePath(QStringLiteral(".trash/") + base);
    for (int n = 2; QFileInfo::exists(target); ++n)
        target = root.filePath(QStringLiteral(".trash/") + base + QLatin1Char('.') + QString::number(n));
    return QDir(root.path()).rename(source, target);
}

// ---- Snapshot file names: "<yyyyMMdd-HHmmss-zzz>[_<label>].md", times in UTC ----

const QString kSnapshotDir = QStringLiteral("snapshots");
const QString kStampFormat = QStringLiteral("yyyyMMdd-HHmmss-zzz");
const int kStampLength = 19;
const int kMaxLabelChars = 80;
const int kMaxEncodedLabelBytes = 150;  // file names are limited to 255 bytes on most systems

QString snapshotRelativePath(const QString &sceneId, const QString &fileName)
{
    return kSnapshotDir + QLatin1Char('/') + sceneId + QLatin1Char('/') + fileName;
}

// Keeps readable text readable (accents, quotes, spaces) and percent-encodes what a file name
// cannot hold or should not hold.
QString encodeLabel(const QString &label)
{
    QString text = label.simplified();
    if (text.size() > kMaxLabelChars)
        text = text.left(kMaxLabelChars).trimmed();
    QString encoded;
    for (int i = 0; i < text.size();) {
        const char32_t cp = text.at(i).isHighSurrogate() && i + 1 < text.size()
            ? QChar::surrogateToUcs4(text.at(i), text.at(i + 1))
            : text.at(i).unicode();
        const int units = cp > 0xFFFF ? 2 : 1;
        const QString piece = text.mid(i, units);
        i += units;
        static const QString unsafe = QStringLiteral("/\\:*?\"<>|%~");
        const bool plain = cp > 0x7F ? QChar::isPrint(cp) && !QChar::isSpace(cp)
                                      : (cp >= 0x20 && cp != 0x7F && !unsafe.contains(QChar(cp)));
        QString out = piece;
        if (!plain) {
            out.clear();
            for (const char byte : piece.toUtf8())
                out += QLatin1Char('%') + QString::number(static_cast<uchar>(byte), 16).rightJustified(2, QLatin1Char('0')).toUpper();
        }
        if (encoded.toUtf8().size() + out.toUtf8().size() > kMaxEncodedLabelBytes)
            break;
        encoded += out;
    }
    return encoded.trimmed();
}

QString decodeLabel(const QString &encoded)
{
    return QUrl::fromPercentEncoding(encoded.toUtf8());
}

bool parseSnapshotName(const QString &fileName, QDateTime *time, QString *label)
{
    if (!fileName.endsWith(QLatin1String(".md")))
        return false;
    const QString stem = fileName.chopped(3);
    if (stem.size() < kStampLength)
        return false;
    // Parsed as a date and a time of day, so no local time zone (and no daylight saving gap) gets involved.
    const QDate date = QDate::fromString(stem.left(8), QStringLiteral("yyyyMMdd"));
    const QTime clock = QTime::fromString(stem.mid(9, 10), QStringLiteral("HHmmss-zzz"));
    if (!date.isValid() || !clock.isValid() || stem.at(8) != QLatin1Char('-'))
        return false;
    QString text;
    if (stem.size() > kStampLength) {
        if (stem.at(kStampLength) != QLatin1Char('_'))
            return false;
        text = decodeLabel(stem.mid(kStampLength + 1));
    }
    *time = QDateTime(date, clock, Qt::UTC);
    *label = text;
    return true;
}

}  // namespace

QString Project::newId()
{
    return QUuid::createUuid().toString(QUuid::Id128).left(10);
}

QString Project::sceneFilePath(const QString &id)
{
    return QStringLiteral("manuscript/") + id + QStringLiteral(".md");
}

QString Project::codexFilePath(const QString &id)
{
    return QStringLiteral("codex/") + id + QStringLiteral(".md");
}

bool Project::isProjectDir(const QString &dir)
{
    return QFileInfo::exists(QDir(dir).filePath(kManifestName));
}

bool Project::create(const QString &parentDir, const QString &title, const QString &author,
                     Project *out, QString *error)
{
    const QDir parent(parentDir);
    const QString slug = slugify(title);
    QString root = parent.filePath(slug);
    int suffix = 2;
    while (QFileInfo::exists(root)
           && !QDir(root).isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot)) {
        root = parent.filePath(slug + QLatin1Char('-') + QString::number(suffix++));
    }
    if (!QDir().mkpath(root)) {
        if (error)
            *error = QObject::tr("Could not create the folder %1").arg(root);
        return false;
    }

    Project p;
    p.rootDir = root;
    p.uid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    p.title = title;
    p.author = author;

    ChapterNode chapter;
    chapter.id = newId();
    chapter.title = QObject::tr("Chapter 1");
    SceneNode scene;
    scene.id = newId();
    scene.title = QObject::tr("Scene 1");
    chapter.scenes.append(scene);
    p.chapters.append(chapter);
    p.sceneMarkdown.insert(scene.id, QString());

    if (!p.save(error))
        return false;
    *out = p;
    return true;
}

bool Project::load(const QString &rootDir, Project *out, QString *error)
{
    const QDir root(rootDir);
    QFile manifest(root.filePath(kManifestName));
    if (!manifest.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QObject::tr("No %1 file found in %2").arg(kManifestName, rootDir);
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(manifest.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QObject::tr("The project manifest is not valid JSON: %1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("format")).toString() != kFormatName) {
        if (error)
            *error = QObject::tr("This folder is not a Novelist project.");
        return false;
    }
    if (obj.value(QStringLiteral("version")).toInt() > kFormatVersion) {
        if (error)
            *error = QObject::tr("This project was created by a newer version of the application.");
        return false;
    }

    Project p;
    p.rootDir = rootDir;
    p.uid = obj.value(QStringLiteral("uid")).toString();
    if (p.uid.isEmpty())
        p.uid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    p.title = obj.value(QStringLiteral("title")).toString();
    p.author = obj.value(QStringLiteral("author")).toString();
    p.language = obj.value(QStringLiteral("language")).toString(QStringLiteral("en"));
    for (const QJsonValue &word : obj.value(QStringLiteral("dictionary")).toArray()) {
        if (!word.toString().isEmpty())
            p.dictionary << word.toString();
    }

    const QJsonArray chapters = obj.value(QStringLiteral("chapters")).toArray();
    for (const QJsonValue &cv : chapters) {
        const QJsonObject co = cv.toObject();
        ChapterNode chapter;
        chapter.id = co.value(QStringLiteral("id")).toString();
        chapter.title = co.value(QStringLiteral("title")).toString();
        for (const QJsonValue &sv : co.value(QStringLiteral("scenes")).toArray()) {
            const QJsonObject so = sv.toObject();
            SceneNode scene;
            scene.id = so.value(QStringLiteral("id")).toString();
            scene.title = so.value(QStringLiteral("title")).toString();
            scene.synopsis = so.value(QStringLiteral("synopsis")).toString();
            QString text;
            readText(root.filePath(sceneFilePath(scene.id)), &text);
            p.sceneMarkdown.insert(scene.id, text);
            chapter.scenes.append(scene);
        }
        p.chapters.append(chapter);
    }

    for (const QJsonValue &ev : obj.value(QStringLiteral("codex")).toArray()) {
        const QJsonObject eo = ev.toObject();
        CodexEntry entry;
        entry.id = eo.value(QStringLiteral("id")).toString();
        entry.category = eo.value(QStringLiteral("category")).toString();
        entry.name = eo.value(QStringLiteral("name")).toString();
        readText(root.filePath(codexFilePath(entry.id)), &entry.body);
        p.codex.append(entry);
    }

    *out = p;
    return true;
}

bool Project::save(QString *error)
{
    const QDir root(rootDir);
    if (!root.mkpath(QStringLiteral("manuscript")) || !root.mkpath(QStringLiteral("codex"))) {
        if (error)
            *error = QObject::tr("Could not create folders inside %1").arg(rootDir);
        return false;
    }

    QJsonArray chapterArray;
    for (const ChapterNode &chapter : std::as_const(chapters)) {
        QJsonArray sceneArray;
        for (const SceneNode &scene : chapter.scenes) {
            if (!writeText(root.filePath(sceneFilePath(scene.id)), sceneMarkdown.value(scene.id), error))
                return false;
            sceneArray.append(QJsonObject{{QStringLiteral("id"), scene.id},
                                          {QStringLiteral("title"), scene.title},
                                          {QStringLiteral("synopsis"), scene.synopsis}});
        }
        chapterArray.append(QJsonObject{{QStringLiteral("id"), chapter.id},
                                        {QStringLiteral("title"), chapter.title},
                                        {QStringLiteral("scenes"), sceneArray}});
    }

    QJsonArray codexArray;
    for (const CodexEntry &entry : std::as_const(codex)) {
        if (!writeText(root.filePath(codexFilePath(entry.id)), entry.body, error))
            return false;
        codexArray.append(QJsonObject{{QStringLiteral("id"), entry.id},
                                      {QStringLiteral("category"), entry.category},
                                      {QStringLiteral("name"), entry.name}});
    }

    // The manifest goes last so a crash never leaves it pointing at missing files.
    QJsonObject manifest{{QStringLiteral("format"), kFormatName},
                         {QStringLiteral("version"), kFormatVersion},
                         {QStringLiteral("uid"), uid},
                         {QStringLiteral("title"), title},
                         {QStringLiteral("author"), author},
                         {QStringLiteral("language"), language},
                         {QStringLiteral("chapters"), chapterArray},
                         {QStringLiteral("codex"), codexArray}};
    if (!dictionary.isEmpty())
        manifest.insert(QStringLiteral("dictionary"), QJsonArray::fromStringList(dictionary));
    if (!writeText(root.filePath(kManifestName),
                   QString::fromUtf8(QJsonDocument(manifest).toJson(QJsonDocument::Indented)), error))
        return false;

    for (const QString &relativePath : std::as_const(pendingTrash))
        moveToTrash(root, relativePath);  // trashed snapshot folders are named after the scene id
    pendingTrash.clear();
    return true;
}

QList<Snapshot> Project::snapshots(const QString &sceneId) const
{
    QList<Snapshot> result;
    if (sceneId.isEmpty() || sceneId.contains(QLatin1Char('/')))
        return result;
    const QDir dir(QDir(rootDir).filePath(kSnapshotDir + QLatin1Char('/') + sceneId));
    QStringList names = dir.entryList({QStringLiteral("*.md")}, QDir::Files);
    names.sort();  // fixed-width UTC stamps: name order is time order
    for (int i = names.size() - 1; i >= 0; --i) {
        Snapshot snapshot;
        if (!parseSnapshotName(names.at(i), &snapshot.time, &snapshot.label))
            continue;  // a file somebody else put there
        snapshot.sceneId = sceneId;
        snapshot.fileName = names.at(i);
        result.append(snapshot);
    }
    return result;
}

bool Project::saveSnapshot(const QString &sceneId, const QString &markdown, const QString &label,
                           Snapshot *out, QString *error)
{
    if (sceneId.isEmpty() || sceneId.contains(QLatin1Char('/'))) {
        if (error)
            *error = QObject::tr("The scene has no valid id.");
        return false;
    }
    const QDir root(rootDir);
    const QString dirPath = kSnapshotDir + QLatin1Char('/') + sceneId;
    if (!root.mkpath(dirPath)) {
        if (error)
            *error = QObject::tr("Could not create the folder %1").arg(root.filePath(dirPath));
        return false;
    }

    const QString encoded = encodeLabel(label);
    QDateTime time = QDateTime::currentDateTimeUtc();
    QString fileName;
    for (;;) {
        fileName = time.toString(kStampFormat) + (encoded.isEmpty() ? QString() : QLatin1Char('_') + encoded)
            + QStringLiteral(".md");
        // Same millisecond, same scene: the stamp alone decides the order, so move on by one.
        const QStringList clash = QDir(root.filePath(dirPath)).entryList({time.toString(kStampFormat) + QLatin1Char('*')},
                                                                         QDir::Files);
        if (clash.isEmpty())
            break;
        time = time.addMSecs(1);
    }
    if (!writeText(root.filePath(snapshotRelativePath(sceneId, fileName)), markdown, error))
        return false;

    if (out) {
        out->sceneId = sceneId;
        out->fileName = fileName;
        out->time = time;
        out->label = decodeLabel(encoded);
    }
    return true;
}

bool Project::readSnapshot(const Snapshot &snapshot, QString *markdown) const
{
    if (!snapshot.isValid() || snapshot.fileName.contains(QLatin1Char('/')) || snapshot.sceneId.contains(QLatin1Char('/')))
        return false;
    return readText(QDir(rootDir).filePath(snapshotRelativePath(snapshot.sceneId, snapshot.fileName)), markdown);
}

Snapshot Project::snapshotWithText(const QString &sceneId, const QString &markdown, bool newestOnly) const
{
    for (const Snapshot &snapshot : snapshots(sceneId)) {
        QString text;
        if (readSnapshot(snapshot, &text) && text == markdown)
            return snapshot;
        if (newestOnly)
            break;
    }
    return {};
}

bool Project::trashSnapshot(const Snapshot &snapshot)
{
    if (!snapshot.isValid() || snapshot.fileName.contains(QLatin1Char('/')) || snapshot.sceneId.contains(QLatin1Char('/')))
        return false;
    const bool moved = moveToTrash(QDir(rootDir), snapshotRelativePath(snapshot.sceneId, snapshot.fileName),
                                   QStringLiteral("snapshot-") + snapshot.sceneId + QLatin1Char('-') + snapshot.fileName);
    if (moved) {
        // Do not leave an empty folder behind for every scene that ever had a snapshot.
        QDir(rootDir).rmdir(kSnapshotDir + QLatin1Char('/') + snapshot.sceneId);
    }
    return moved;
}

void Project::trashScene(const QString &id)
{
    pendingTrash << sceneFilePath(id);
    // The snapshots belong to the scene and go with it. They are still in .trash/ as plain files.
    if (!id.isEmpty() && QFileInfo::exists(QDir(rootDir).filePath(kSnapshotDir + QLatin1Char('/') + id)))
        pendingTrash << kSnapshotDir + QLatin1Char('/') + id;
    sceneMarkdown.remove(id);
}

void Project::trashCodex(const QString &id)
{
    pendingTrash << codexFilePath(id);
}

int Project::wordCount(const QString &text)
{
    static const QRegularExpression word(
        QStringLiteral("[\\p{L}\\p{N}][\\p{L}\\p{N}'’-]*"));
    int count = 0;
    QRegularExpressionMatchIterator it = word.globalMatch(text);
    while (it.hasNext()) {
        it.next();
        ++count;
    }
    return count;
}

int Project::totalWordCount() const
{
    int total = 0;
    for (const ChapterNode &chapter : chapters)
        for (const SceneNode &scene : chapter.scenes)
            total += wordCount(sceneMarkdown.value(scene.id));
    return total;
}
