// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QFont>
#include <QHash>
#include <QMainWindow>
#include <QTimer>

#include <functional>

#include "project.h"
#include "search.h"

class CodexPanel;
class EditorWidget;
class FindBar;
class ManuscriptTree;
class QAction;
class QDockWidget;
class QLabel;
class QMenu;
class QShortcut;
class QStackedWidget;
class QTextDocument;
class QTreeWidgetItem;
class SearchResults;
class SnapshotsPanel;
class SpellChecker;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool createProject(const QString &parentDir, const QString &title, const QString &author);
    bool openProject(const QString &dir);
    bool saveAll();

    // Removes a chapter or scene from the tree and moves its files to .trash/
    // on the next save. deleteCurrent() asks for confirmation first.
    void removeItem(QTreeWidgetItem *item);

    bool hasProject() const { return hasProject_; }
    const Project &project() const { return project_; }
    ManuscriptTree *tree() const { return tree_; }
    EditorWidget *editor() const { return editor_; }
    CodexPanel *codex() const { return codex_; }
    FindBar *findBar() const { return findBar_; }
    SearchResults *searchResults() const { return results_; }
    SnapshotsPanel *snapshotsPanel() const { return snapshots_; }
    SpellChecker *spellChecker() const { return spell_; }
    QString currentSceneId() const { return currentSceneId_; }
    bool focusMode() const { return focusMode_; }

public slots:
    void setFocusMode(bool on);
    void newScene();
    void newChapter();
    void deleteCurrent();
    void renameCurrent();
    void editSynopsis();
    void exportManuscript();
    void editProperties();

    void showFindBar();
    void hideFindBar();
    void findNext();
    void findPrevious();
    void findAll();
    void replaceCurrent();
    void replaceAllInScene();
    void replaceAllInManuscript();

    // Scene snapshots. takeSnapshot() asks for a label; snapshotCurrentScene() takes the snapshot
    // directly. Both return without a snapshot when the scene is empty or unchanged since its
    // latest snapshot, and say so in the status bar.
    void takeSnapshot();
    bool snapshotCurrentScene(const QString &label);

    void nextMisspelling();
    void previousMisspelling();
    void editDictionary();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    void buildMenus();
    void newProject();
    void openProjectDialog();
    void closeCurrentProject();
    void setProjectOpen(bool open);

    QTextDocument *documentFor(const QString &id);
    void openScene(const QString &id);
    void rememberCursor();
    // Serializes every edited scene into the model. Returns how many scenes had
    // to be stored without bold and italic (see MarkdownIO::toMarkdown).
    int flushDocuments();
    void syncModelFromTree();
    void showTreeContextMenu(const QPoint &pos);

    void markDirty();
    void updateTitle();
    void onDocumentChanged(const QString &id);
    void refreshWordCount();
    void updateWordStatus();
    void changeFontSize(int delta);
    void chooseFont();
    void applyFont();
    void toggleBold();
    void toggleItalic();

    using Matcher = std::function<QList<Search::Match>(QTextDocument *)>;
    // Selects the next (or previous) item the matcher finds, in this scene first and then in
    // the others in manuscript order, wrapping around. Returns false when there is none.
    bool step(const Matcher &matcher, bool backward, bool *wrapped = nullptr);
    bool findStep(bool backward);
    void selectRange(const Search::Match &match);
    void updateFindHighlights(const QString &note = QString());
    void goToHit(const QString &sceneId, int ordinal);
    bool validSearch(QRegularExpression *re, bool report);

    void refreshSnapshots();
    void compareSnapshot(const Snapshot &snapshot);
    void restoreSnapshot(const Snapshot &snapshot);
    void deleteSnapshot(const Snapshot &snapshot);

    bool spellStep(bool backward);
    void applySpellLanguage();
    void chooseSpellLanguage(const QString &tag);
    void rebuildSpellLanguageMenu();
    void showAbout();
    void updateSpellActions();

    Project project_;
    bool hasProject_ = false;
    bool dirty_ = false;
    bool focusMode_ = false;
    bool treeDockWasVisible_ = true;
    bool codexDockWasVisible_ = true;
    bool resultsDockWasVisible_ = false;
    bool snapshotsDockWasVisible_ = false;
    bool wasMaximized_ = false;

    QString currentSceneId_;
    QString pendingWordCountId_;
    QHash<QString, QTextDocument *> docs_;
    QHash<QString, int> cursorPositions_;
    QTextDocument *emptyDoc_ = nullptr;
    QFont editorFont_;

    QStackedWidget *stack_ = nullptr;
    ManuscriptTree *tree_ = nullptr;
    EditorWidget *editor_ = nullptr;
    CodexPanel *codex_ = nullptr;
    QDockWidget *treeDock_ = nullptr;
    QDockWidget *codexDock_ = nullptr;
    QDockWidget *resultsDock_ = nullptr;
    QDockWidget *snapshotsDock_ = nullptr;
    SnapshotsPanel *snapshots_ = nullptr;
    FindBar *findBar_ = nullptr;
    SearchResults *results_ = nullptr;
    SearchOptions resultsOptions_;  // what the results list was built from
    QLabel *sceneWordsLabel_ = nullptr;
    QLabel *totalWordsLabel_ = nullptr;
    QAction *focusAction_ = nullptr;
    QAction *typewriterAction_ = nullptr;
    QShortcut *escapeShortcut_ = nullptr;
    QList<QAction *> projectActions_;
    SpellChecker *spell_ = nullptr;
    QAction *spellToggleAction_ = nullptr;
    QList<QAction *> spellProjectActions_;  // need a project and a dictionary library
    QMenu *spellLanguageMenu_ = nullptr;

    QTimer autosaveTimer_;
    QTimer wordCountTimer_;
    QTimer highlightTimer_;
};
