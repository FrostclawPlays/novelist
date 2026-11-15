// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// A scene is the unit of writing. Its text lives in its own Markdown file.
struct SceneNode {
    QString id;
    QString title;
    QString synopsis;
};

// A chapter groups scenes. It has no text of its own.
struct ChapterNode {
    QString id;
    QString title;
    QList<SceneNode> scenes;
};

// Characters, places, and free-form notes. The body is plain text or Markdown.
struct CodexEntry {
    QString id;
    QString category;  // "Character", "Place", or "Note"
    QString name;
    QString body;
};

// A saved copy of one scene's text. The text itself is a plain Markdown file in the
// project's snapshots folder; this struct only describes where it is.
struct Snapshot {
    QString sceneId;
    QString fileName;  // inside snapshots/<scene id>/; empty for "no snapshot"
    QDateTime time;    // UTC, to the millisecond
    QString label;     // may be empty

    bool isValid() const { return !fileName.isEmpty(); }
};

// In-memory model of a novel project plus its on-disk format.
//
// Layout of a project folder:
//   novel.json            manifest: metadata, chapter/scene order, codex index, and the
//                         project dictionary ("dictionary", only when it has words)
//   manuscript/<id>.md    one Markdown file per scene
//   codex/<id>.md         one Markdown file per codex entry
//   snapshots/<id>/       saved copies of one scene, named "<UTC time>[_<label>].md"
//   .trash/               files removed from the project are moved here
//
// The manifest is the authority for titles and ordering. The Markdown files
// contain only prose, so they stay readable and diff-friendly in any tool.
class Project {
public:
    QString rootDir;
    QString uid;
    QString title;
    QString author;
    QString language = QStringLiteral("en");
    // Words the spell checker accepts in this project (names, invented places and terms).
    QStringList dictionary;
    QList<ChapterNode> chapters;
    QList<CodexEntry> codex;
    QHash<QString, QString> sceneMarkdown;  // scene id -> Markdown text

    // Relative paths (inside rootDir) that save() moves into .trash/.
    QStringList pendingTrash;

    static QString newId();
    static QString sceneFilePath(const QString &id);
    static QString codexFilePath(const QString &id);
    static bool isProjectDir(const QString &dir);

    // Creates a new project folder named after the title inside parentDir.
    static bool create(const QString &parentDir, const QString &title, const QString &author,
                       Project *out, QString *error);
    static bool load(const QString &rootDir, Project *out, QString *error);

    // Writes every file that changed, then the manifest, then moves trashed files.
    bool save(QString *error);

    void trashScene(const QString &id);
    void trashCodex(const QString &id);

    // Snapshots are written to disk at once; they do not wait for save(). The newest comes first.
    QList<Snapshot> snapshots(const QString &sceneId) const;
    // Stores the text as a new snapshot. Two snapshots of one scene never share a name, even
    // when taken in the same millisecond. Over-long labels are shortened.
    bool saveSnapshot(const QString &sceneId, const QString &markdown, const QString &label,
                      Snapshot *out, QString *error);
    bool readSnapshot(const Snapshot &snapshot, QString *markdown) const;
    // The newest snapshot (or, with newestOnly false, the newest of all) that holds exactly this
    // text. Invalid when there is none.
    Snapshot snapshotWithText(const QString &sceneId, const QString &markdown, bool newestOnly) const;
    // Moves the snapshot file into .trash/ at once. Returns false if the file could not be moved.
    bool trashSnapshot(const Snapshot &snapshot);

    static int wordCount(const QString &text);
    int totalWordCount() const;
};
