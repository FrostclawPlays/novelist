// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "mainwindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QActionGroup>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QVBoxLayout>
#include <utility>

#include "aboutdialog.h"
#include "codexpanel.h"
#include "editorwidget.h"
#include "exporter.h"
#include "findbar.h"
#include "manuscripttree.h"
#include "markdownio.h"
#include "searchresults.h"
#include "snapshotcomparedialog.h"
#include "snapshotspanel.h"
#include "spellchecker.h"
#include "spellhighlighter.h"

namespace {

QString defaultProjectsDir()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath(QStringLiteral("Novels"));
}

// "1 match" or "5 matches": the caller passes both forms, each with a %1 for the number.
QString counted(int n, const QString &one, const QString &many)
{
    return (n == 1 ? one : many).arg(n);
}

}  // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    QSettings settings;
    editorFont_ = QFont(settings.value(QStringLiteral("editor/fontFamily"), QStringLiteral("Serif")).toString());
    editorFont_.setStyleHint(QFont::Serif);
    editorFont_.setPointSize(settings.value(QStringLiteral("editor/fontSize"), 14).toInt());

    spell_ = new SpellChecker(this);
    spell_->setEnabled(settings.value(QStringLiteral("spelling/enabled"), true).toBool());
    connect(spell_, &SpellChecker::personalWordsChanged, this, [this] {
        project_.dictionary = spell_->personalWords();
        if (hasProject_)
            markDirty();
    });

    buildUi();
    editor_->setSpellChecker(spell_);
    buildMenus();

    autosaveTimer_.setSingleShot(true);
    autosaveTimer_.setInterval(5000);
    connect(&autosaveTimer_, &QTimer::timeout, this, [this] { saveAll(); });

    wordCountTimer_.setSingleShot(true);
    wordCountTimer_.setInterval(250);
    connect(&wordCountTimer_, &QTimer::timeout, this, &MainWindow::refreshWordCount);

    highlightTimer_.setSingleShot(true);
    highlightTimer_.setInterval(150);
    connect(&highlightTimer_, &QTimer::timeout, this, [this] { updateFindHighlights(); });

    restoreGeometry(settings.value(QStringLiteral("window/geometry")).toByteArray());
    restoreState(settings.value(QStringLiteral("window/state")).toByteArray());
    typewriterAction_->setChecked(settings.value(QStringLiteral("editor/typewriter"), false).toBool());
    resultsDock_->hide();

    setProjectOpen(false);
    updateTitle();

    const QString last = settings.value(QStringLiteral("project/last")).toString();
    if (!last.isEmpty() && Project::isProjectDir(last))
        openProject(last);
}

MainWindow::~MainWindow()
{
    // Scene documents are owned by the window, not the editor. Hand the editor
    // a document of its own so it never points at one that is being deleted.
    editor_->setDocument(new QTextDocument(editor_));
}

void MainWindow::buildUi()
{
    resize(1280, 800);

    auto *welcome = new QWidget;
    auto *welcomeLayout = new QVBoxLayout(welcome);
    welcomeLayout->addStretch();
    auto *heading = new QLabel(tr("<h1>Novelist</h1>"));
    heading->setAlignment(Qt::AlignCenter);
    auto *blurb = new QLabel(tr("Create a new novel or open an existing project folder."));
    blurb->setAlignment(Qt::AlignCenter);
    auto *newButton = new QPushButton(tr("New Project…"));
    auto *openButton = new QPushButton(tr("Open Project…"));
    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch();
    buttonRow->addWidget(newButton);
    buttonRow->addWidget(openButton);
    buttonRow->addStretch();
    welcomeLayout->addWidget(heading);
    welcomeLayout->addWidget(blurb);
    welcomeLayout->addSpacing(12);
    welcomeLayout->addLayout(buttonRow);
    welcomeLayout->addStretch();
    connect(newButton, &QPushButton::clicked, this, &MainWindow::newProject);
    connect(openButton, &QPushButton::clicked, this, &MainWindow::openProjectDialog);

    editor_ = new EditorWidget;
    emptyDoc_ = new QTextDocument(this);
    editor_->setDocument(emptyDoc_);
    editor_->setReadOnly(true);

    stack_ = new QStackedWidget;
    stack_->addWidget(welcome);
    stack_->addWidget(editor_);

    // The find bar sits under the editor, inside the central widget, so it stays usable in focus mode.
    findBar_ = new FindBar;
    auto *central = new QWidget;
    auto *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    centralLayout->addWidget(stack_, 1);
    centralLayout->addWidget(findBar_);
    setCentralWidget(central);

    tree_ = new ManuscriptTree;
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *addSceneButton = new QPushButton(tr("Add Scene"));
    auto *addChapterButton = new QPushButton(tr("Add Chapter"));
    auto *treeButtons = new QHBoxLayout;
    treeButtons->addWidget(addSceneButton);
    treeButtons->addWidget(addChapterButton);
    auto *treePanel = new QWidget;
    auto *treeLayout = new QVBoxLayout(treePanel);
    treeLayout->setContentsMargins(4, 4, 4, 4);
    treeLayout->addWidget(tree_, 1);
    treeLayout->addLayout(treeButtons);
    treeDock_ = new QDockWidget(tr("Manuscript"), this);
    treeDock_->setObjectName(QStringLiteral("manuscriptDock"));
    treeDock_->setWidget(treePanel);
    addDockWidget(Qt::LeftDockWidgetArea, treeDock_);

    codex_ = new CodexPanel;
    codexDock_ = new QDockWidget(tr("Codex"), this);
    codexDock_->setObjectName(QStringLiteral("codexDock"));
    codexDock_->setWidget(codex_);
    addDockWidget(Qt::RightDockWidgetArea, codexDock_);

    snapshots_ = new SnapshotsPanel;
    snapshotsDock_ = new QDockWidget(tr("Snapshots"), this);
    snapshotsDock_->setObjectName(QStringLiteral("snapshotsDock"));
    snapshotsDock_->setWidget(snapshots_);
    addDockWidget(Qt::RightDockWidgetArea, snapshotsDock_);
    tabifyDockWidget(codexDock_, snapshotsDock_);
    codexDock_->raise();

    results_ = new SearchResults;
    resultsDock_ = new QDockWidget(tr("Search Results"), this);
    resultsDock_->setObjectName(QStringLiteral("resultsDock"));
    resultsDock_->setWidget(results_);
    addDockWidget(Qt::BottomDockWidgetArea, resultsDock_);
    resultsDock_->hide();

    sceneWordsLabel_ = new QLabel;
    totalWordsLabel_ = new QLabel;
    statusBar()->addPermanentWidget(sceneWordsLabel_);
    statusBar()->addPermanentWidget(totalWordsLabel_);

    escapeShortcut_ = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escapeShortcut_->setEnabled(false);  // only active in focus mode, so Esc still cancels renames
    connect(escapeShortcut_, &QShortcut::activated, this, [this] { setFocusMode(false); });

    connect(addSceneButton, &QPushButton::clicked, this, &MainWindow::newScene);
    connect(addChapterButton, &QPushButton::clicked, this, &MainWindow::newChapter);
    connect(tree_, &ManuscriptTree::sceneSelected, this, &MainWindow::openScene);
    connect(tree_, &ManuscriptTree::structureChanged, this, &MainWindow::markDirty);
    connect(tree_, &ManuscriptTree::titleEdited, this, &MainWindow::markDirty);
    connect(tree_, &ManuscriptTree::titleEdited, this, &MainWindow::refreshSnapshots);  // the panel names the scene
    connect(snapshots_, &SnapshotsPanel::takeRequested, this, qOverload<>(&MainWindow::takeSnapshot));
    connect(snapshots_, &SnapshotsPanel::compareRequested, this, &MainWindow::compareSnapshot);
    connect(snapshots_, &SnapshotsPanel::restoreRequested, this, &MainWindow::restoreSnapshot);
    connect(snapshots_, &SnapshotsPanel::deleteRequested, this, &MainWindow::deleteSnapshot);
    connect(tree_, &QWidget::customContextMenuRequested, this, &MainWindow::showTreeContextMenu);
    connect(codex_, &CodexPanel::changed, this, &MainWindow::markDirty);
    connect(codex_, &CodexPanel::entryRemoved, this, [this](const QString &id) { project_.trashCodex(id); });
    connect(findBar_, &FindBar::queryChanged, this, [this] { updateFindHighlights(); });
    connect(findBar_, &FindBar::findNextRequested, this, &MainWindow::findNext);
    connect(findBar_, &FindBar::findPreviousRequested, this, &MainWindow::findPrevious);
    connect(findBar_, &FindBar::findAllRequested, this, &MainWindow::findAll);
    connect(findBar_, &FindBar::replaceRequested, this, &MainWindow::replaceCurrent);
    connect(findBar_, &FindBar::replaceAllInSceneRequested, this, &MainWindow::replaceAllInScene);
    connect(findBar_, &FindBar::replaceAllInManuscriptRequested, this, &MainWindow::replaceAllInManuscript);
    connect(findBar_, &FindBar::closeRequested, this, &MainWindow::hideFindBar);
    connect(results_, &SearchResults::hitActivated, this, &MainWindow::goToHit);

    applyFont();
}

void MainWindow::buildMenus()
{
    // Every action is also added to the window itself, so shortcuts keep
    // working while the menu bar is hidden in focus mode.
    auto add = [this](QMenu *menu, const QString &text, const QKeySequence &shortcut, auto slot,
                      bool needsProject) {
        QAction *action = menu->addAction(text);
        if (!shortcut.isEmpty())
            action->setShortcut(shortcut);
        connect(action, &QAction::triggered, this, slot);
        addAction(action);
        if (needsProject)
            projectActions_.append(action);
        return action;
    };

    QMenu *file = menuBar()->addMenu(tr("&File"));
    add(file, tr("&New Project…"), QKeySequence(), [this] { newProject(); }, false);
    add(file, tr("&Open Project…"), QKeySequence::Open, [this] { openProjectDialog(); }, false);
    file->addSeparator();
    add(file, tr("&Save"), QKeySequence::Save, [this] { saveAll(); }, true);
    add(file, tr("&Export Manuscript…"), QKeySequence(Qt::CTRL | Qt::Key_E), [this] { exportManuscript(); }, true);
    add(file, tr("Project &Properties…"), QKeySequence(), [this] { editProperties(); }, true);
    file->addSeparator();
    add(file, tr("&Quit"), QKeySequence::Quit, [this] { close(); }, false);

    QMenu *edit = menuBar()->addMenu(tr("&Edit"));
    add(edit, tr("&Undo"), QKeySequence::Undo, [this] { editor_->undo(); }, true);
    add(edit, tr("&Redo"), QKeySequence::Redo, [this] { editor_->redo(); }, true);
    edit->addSeparator();
    add(edit, tr("Cu&t"), QKeySequence::Cut, [this] { editor_->cut(); }, true);
    add(edit, tr("&Copy"), QKeySequence::Copy, [this] { editor_->copy(); }, true);
    add(edit, tr("&Paste"), QKeySequence::Paste, [this] { editor_->paste(); }, true);
    edit->addSeparator();
    add(edit, tr("&Find…"), QKeySequence::Find, [this] { showFindBar(); }, true);
    add(edit, tr("Find &Next"), QKeySequence::FindNext, [this] { findNext(); }, true);
    add(edit, tr("Find &Previous"), QKeySequence::FindPrevious, [this] { findPrevious(); }, true);
    add(edit, tr("&Replace…"), QKeySequence::Replace, [this] { showFindBar(); }, true);
    add(edit, tr("Find in &Manuscript…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F), [this] {
        showFindBar();
        findAll();
    }, true);
    edit->addSeparator();
    add(edit, tr("&Bold"), QKeySequence(Qt::CTRL | Qt::Key_B), [this] { toggleBold(); }, true);
    add(edit, tr("&Italic"), QKeySequence(Qt::CTRL | Qt::Key_I), [this] { toggleItalic(); }, true);

    QMenu *manuscript = menuBar()->addMenu(tr("&Manuscript"));
    add(manuscript, tr("New &Scene"), QKeySequence(Qt::CTRL | Qt::Key_N), [this] { newScene(); }, true);
    add(manuscript, tr("New &Chapter"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), [this] { newChapter(); }, true);
    manuscript->addSeparator();
    add(manuscript, tr("&Rename"), QKeySequence(Qt::Key_F2), [this] { renameCurrent(); }, true);
    add(manuscript, tr("Edit S&ynopsis…"), QKeySequence(), [this] { editSynopsis(); }, true);
    add(manuscript, tr("Move &Up"), QKeySequence(Qt::ALT | Qt::Key_Up), [this] { tree_->moveCurrent(-1); }, true);
    add(manuscript, tr("Move &Down"), QKeySequence(Qt::ALT | Qt::Key_Down), [this] { tree_->moveCurrent(1); }, true);
    manuscript->addSeparator();
    add(manuscript, tr("Take Sna&pshot…"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_S), [this] { takeSnapshot(); }, true)
        ->setObjectName(QStringLiteral("takeSnapshotAction"));
    manuscript->addSeparator();
    add(manuscript, tr("&Delete…"), QKeySequence(), [this] { deleteCurrent(); }, true);

    QMenu *tools = menuBar()->addMenu(tr("&Tools"));
    spellToggleAction_ = add(tools, tr("Check &Spelling as You Type"), QKeySequence(), [] {}, false);
    spellToggleAction_->setObjectName(QStringLiteral("spellToggleAction"));
    spellToggleAction_->setCheckable(true);
    spellToggleAction_->setChecked(spell_->enabled());
    connect(spellToggleAction_, &QAction::toggled, this, [this](bool on) {
        spell_->setEnabled(on);
        QSettings().setValue(QStringLiteral("spelling/enabled"), on);
    });
    spellProjectActions_ << add(tools, tr("&Next Misspelled Word"), QKeySequence(Qt::Key_F7),
                                [this] { nextMisspelling(); }, false);
    spellProjectActions_.last()->setObjectName(QStringLiteral("nextMisspellingAction"));
    spellProjectActions_ << add(tools, tr("&Previous Misspelled Word"), QKeySequence(Qt::SHIFT | Qt::Key_F7),
                                [this] { previousMisspelling(); }, false);
    spellProjectActions_.last()->setObjectName(QStringLiteral("previousMisspellingAction"));
    spellLanguageMenu_ = tools->addMenu(tr("Spelling &Language"));
    spellLanguageMenu_->setObjectName(QStringLiteral("spellLanguageMenu"));
    connect(spellLanguageMenu_, &QMenu::aboutToShow, this, &MainWindow::rebuildSpellLanguageMenu);
    spellProjectActions_ << spellLanguageMenu_->menuAction();
    spellProjectActions_ << add(tools, tr("Project &Dictionary…"), QKeySequence(), [this] { editDictionary(); }, false);
    updateSpellActions();
    connect(spell_, &SpellChecker::changed, this, &MainWindow::updateSpellActions);

    QMenu *view = menuBar()->addMenu(tr("&View"));
    focusAction_ = add(view, tr("&Focus Mode"), QKeySequence(Qt::Key_F11), [this] { setFocusMode(!focusMode_); }, true);
    focusAction_->setCheckable(true);
    typewriterAction_ = add(view, tr("&Typewriter Scrolling"), QKeySequence(Qt::CTRL | Qt::Key_T), [] {}, true);
    typewriterAction_->setCheckable(true);
    connect(typewriterAction_, &QAction::toggled, this, [this](bool on) {
        editor_->setTypewriterMode(on);
        QSettings().setValue(QStringLiteral("editor/typewriter"), on);
    });
    view->addSeparator();
    view->addAction(treeDock_->toggleViewAction());
    view->addAction(codexDock_->toggleViewAction());
    view->addAction(snapshotsDock_->toggleViewAction());
    view->addAction(resultsDock_->toggleViewAction());
    view->addSeparator();
    add(view, tr("Increase Font Size"), QKeySequence::ZoomIn, [this] { changeFontSize(1); }, false);
    add(view, tr("Decrease Font Size"), QKeySequence::ZoomOut, [this] { changeFontSize(-1); }, false);
    add(view, tr("Editor &Font…"), QKeySequence(), [this] { chooseFont(); }, false);

    QMenu *help = menuBar()->addMenu(tr("&Help"));
    add(help, tr("&About Novelist"), QKeySequence(), [this] { showAbout(); }, false)
        ->setObjectName(QStringLiteral("aboutAction"));
}

void MainWindow::setProjectOpen(bool open)
{
    hasProject_ = open;
    stack_->setCurrentIndex(open ? 1 : 0);
    treeDock_->setEnabled(open);
    codexDock_->setEnabled(open);
    snapshotsDock_->setEnabled(open);
    for (QAction *action : std::as_const(projectActions_))
        action->setEnabled(open);
    sceneWordsLabel_->setVisible(open);
    totalWordsLabel_->setVisible(open);
    if (!open)
        findBar_->hide();
    updateSpellActions();
}

void MainWindow::newProject()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("New Project"));
    auto *form = new QFormLayout(&dialog);
    auto *titleEdit = new QLineEdit;
    auto *authorEdit = new QLineEdit;
    auto *locationEdit = new QLineEdit(defaultProjectsDir());
    auto *browse = new QPushButton(tr("Browse…"));
    auto *locationRow = new QHBoxLayout;
    locationRow->addWidget(locationEdit, 1);
    locationRow->addWidget(browse);
    form->addRow(tr("Title"), titleEdit);
    form->addRow(tr("Author"), authorEdit);
    form->addRow(tr("Save in"), locationRow);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);

    connect(titleEdit, &QLineEdit::textChanged, &dialog, [buttons](const QString &text) {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!text.trimmed().isEmpty());
    });
    connect(browse, &QPushButton::clicked, &dialog, [&] {
        const QString dir = QFileDialog::getExistingDirectory(&dialog, tr("Choose a folder"), locationEdit->text());
        if (!dir.isEmpty())
            locationEdit->setText(dir);
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted)
        createProject(locationEdit->text(), titleEdit->text().trimmed(), authorEdit->text().trimmed());
}

bool MainWindow::createProject(const QString &parentDir, const QString &title, const QString &author)
{
    if (hasProject_ && !saveAll())
        return false;
    QDir().mkpath(parentDir);
    Project created;
    QString error;
    if (!Project::create(parentDir, title, author, &created, &error)) {
        QMessageBox::warning(this, tr("Could not create project"), error);
        return false;
    }
    return openProject(created.rootDir);
}

void MainWindow::openProjectDialog()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("Open Project Folder"), QSettings().value(QStringLiteral("project/last")).toString());
    if (dir.isEmpty())
        return;
    if (!Project::isProjectDir(dir)) {
        QMessageBox::warning(this, tr("Not a project"),
                             tr("That folder does not contain a novel.json file."));
        return;
    }
    openProject(dir);
}

bool MainWindow::openProject(const QString &dir)
{
    if (hasProject_ && !saveAll())
        return false;

    Project loaded;
    QString error;
    if (!Project::load(dir, &loaded, &error)) {
        QMessageBox::warning(this, tr("Could not open project"), error);
        return false;
    }

    closeCurrentProject();
    project_ = loaded;
    spell_->setPersonalWords(project_.dictionary);

    QHash<QString, int> counts;
    for (const ChapterNode &chapter : std::as_const(project_.chapters))
        for (const SceneNode &scene : chapter.scenes)
            counts.insert(scene.id, Project::wordCount(project_.sceneMarkdown.value(scene.id)));

    setProjectOpen(true);
    applySpellLanguage();
    tree_->setChapters(project_.chapters, counts);
    codex_->setEntries(project_.codex);
    if (QTreeWidgetItem *first = tree_->firstScene())
        tree_->setCurrentItem(first);
    updateWordStatus();

    dirty_ = false;
    setWindowModified(false);
    updateTitle();
    QSettings().setValue(QStringLiteral("project/last"), project_.rootDir);
    return true;
}

void MainWindow::closeCurrentProject()
{
    autosaveTimer_.stop();
    wordCountTimer_.stop();
    editor_->setDocument(emptyDoc_);
    editor_->setReadOnly(true);
    qDeleteAll(docs_);
    docs_.clear();
    cursorPositions_.clear();
    currentSceneId_.clear();
    pendingWordCountId_.clear();
    tree_->clear();
    codex_->setEntries({});
    results_->setHits({});
    resultsDock_->hide();
    editor_->setHighlights({});
    spell_->setPersonalWords({});
    spell_->clearIgnoredWords();
    refreshSnapshots();
}

bool MainWindow::saveAll()
{
    if (!hasProject_)
        return true;
    autosaveTimer_.stop();
    const int simplified = flushDocuments();
    syncModelFromTree();
    project_.codex = codex_->entries();

    QString error;
    if (!project_.save(&error)) {
        statusBar()->showMessage(tr("Save failed: %1").arg(error), 10000);
        return false;
    }
    for (QTextDocument *doc : std::as_const(docs_))
        doc->setModified(false);
    dirty_ = false;
    setWindowModified(false);
    if (simplified > 0)
        statusBar()->showMessage(
            tr("Saved. Some bold or italic could not be stored in %1; the text itself is intact.")
                .arg(counted(simplified, tr("%1 scene"), tr("%1 scenes"))),
            12000);
    else
        statusBar()->showMessage(tr("Saved"), 2000);
    return true;
}

int MainWindow::flushDocuments()
{
    int simplified = 0;
    for (auto it = docs_.cbegin(); it != docs_.cend(); ++it) {
        if (!it.value()->isModified())
            continue;  // untouched scenes are never rewritten
        bool scenePlain = false;
        project_.sceneMarkdown[it.key()] = MarkdownIO::toMarkdown(it.value(), &scenePlain);
        if (scenePlain)
            ++simplified;
    }
    return simplified;
}

void MainWindow::syncModelFromTree()
{
    project_.chapters = tree_->chapters();
}

void MainWindow::markDirty()
{
    if (!hasProject_)
        return;
    dirty_ = true;
    setWindowModified(true);
    if (!autosaveTimer_.isActive())
        autosaveTimer_.start();  // save at most five seconds after the first unsaved change
}

void MainWindow::updateTitle()
{
    setWindowTitle(hasProject_ ? tr("%1[*] — Novelist").arg(project_.title) : tr("Novelist"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (hasProject_ && !saveAll()) {
        const auto answer = QMessageBox::warning(
            this, tr("Save failed"), tr("Your changes could not be saved. Close anyway?"),
            QMessageBox::Close | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer == QMessageBox::Cancel) {
            event->ignore();
            return;
        }
    }
    if (focusMode_)
        setFocusMode(false);  // so the normal layout is what gets remembered
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/state"), saveState());
    event->accept();
}

void MainWindow::editProperties()
{
    if (!hasProject_)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Project Properties"));
    auto *form = new QFormLayout(&dialog);
    auto *titleEdit = new QLineEdit(project_.title);
    auto *authorEdit = new QLineEdit(project_.author);
    auto *languageEdit = new QLineEdit(project_.language);
    languageEdit->setPlaceholderText(tr("Language code such as en, de, or fr"));
    form->addRow(tr("Title"), titleEdit);
    form->addRow(tr("Author"), authorEdit);
    form->addRow(tr("Language"), languageEdit);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!titleEdit->text().trimmed().isEmpty())
        project_.title = titleEdit->text().trimmed();
    project_.author = authorEdit->text().trimmed();
    project_.language = languageEdit->text().trimmed().isEmpty() ? QStringLiteral("en")
                                                                 : languageEdit->text().trimmed();
    applySpellLanguage();
    updateTitle();
    markDirty();
}

QTextDocument *MainWindow::documentFor(const QString &id)
{
    if (QTextDocument *existing = docs_.value(id))
        return existing;
    auto *doc = new QTextDocument(this);
    MarkdownIO::fromMarkdown(doc, project_.sceneMarkdown.value(id));
    EditorWidget::prepareDocument(doc, editorFont_);
    // Owned by the document. Marking the words now, before the change signal is connected,
    // keeps the highlighter's own delayed first pass from counting as an edit.
    (new SpellHighlighter(doc, spell_))->rehighlight();
    doc->setModified(false);
    connect(doc, &QTextDocument::contentsChanged, this, [this, id] { onDocumentChanged(id); });
    docs_.insert(id, doc);
    return doc;
}

void MainWindow::rememberCursor()
{
    if (!currentSceneId_.isEmpty() && docs_.contains(currentSceneId_))
        cursorPositions_[currentSceneId_] = editor_->textCursor().position();
}

void MainWindow::openScene(const QString &id)
{
    if (id.isEmpty() || id == currentSceneId_)
        return;
    rememberCursor();
    currentSceneId_ = id;

    QTextDocument *doc = documentFor(id);
    editor_->setDocument(doc);
    editor_->setReadOnly(false);
    QTextCursor cursor(doc);
    cursor.setPosition(qBound(0, cursorPositions_.value(id), qMax(0, doc->characterCount() - 1)));
    editor_->setTextCursor(cursor);
    editor_->ensureCursorVisible();
    updateWordStatus();
    refreshSnapshots();
    if (findBar_->isVisible())
        updateFindHighlights();
}

void MainWindow::onDocumentChanged(const QString &id)
{
    if (spell_->isRefreshing())
        return;  // only the spelling marks were redrawn, the text is the same
    markDirty();
    pendingWordCountId_ = id;
    wordCountTimer_.start();
    if (id == currentSceneId_ && findBar_->isVisible())
        highlightTimer_.start();
}

void MainWindow::refreshWordCount()
{
    QTextDocument *doc = docs_.value(pendingWordCountId_);
    if (!doc)
        return;
    tree_->setWordCount(pendingWordCountId_, Project::wordCount(doc->toPlainText()));
    updateWordStatus();
}

void MainWindow::updateWordStatus()
{
    int sceneWords = 0;
    if (!currentSceneId_.isEmpty())
        sceneWords = tree_->wordsOf(tree_->itemForId(currentSceneId_));
    sceneWordsLabel_->setText(tr("Scene: %L1 words").arg(sceneWords));
    totalWordsLabel_->setText(tr("Manuscript: %L1 words").arg(tree_->totalWords()));
}

void MainWindow::newScene()
{
    if (!hasProject_)
        return;
    QTreeWidgetItem *current = tree_->currentItem();
    QTreeWidgetItem *chapter = nullptr;
    if (current)
        chapter = ManuscriptTree::isChapter(current) ? current : current->parent();
    else if (tree_->topLevelItemCount() > 0)
        chapter = tree_->topLevelItem(tree_->topLevelItemCount() - 1);
    if (!chapter)
        chapter = tree_->addChapter(tr("Chapter 1"), Project::newId());

    const int index = (current && !ManuscriptTree::isChapter(current)) ? chapter->indexOfChild(current) + 1
                                                                       : chapter->childCount();
    const QString id = Project::newId();
    project_.sceneMarkdown.insert(id, QString());
    QTreeWidgetItem *item = tree_->addScene(chapter, tr("Scene %1").arg(chapter->childCount() + 1), id, index);
    tree_->setCurrentItem(item);  // opens the scene through sceneSelected
    markDirty();
    editor_->setFocus();
}

void MainWindow::newChapter()
{
    if (!hasProject_)
        return;
    QTreeWidgetItem *current = tree_->currentItem();
    QTreeWidgetItem *currentChapter = current ? (ManuscriptTree::isChapter(current) ? current : current->parent())
                                              : nullptr;
    const int index = currentChapter ? tree_->indexOfTopLevelItem(currentChapter) + 1 : tree_->topLevelItemCount();
    QTreeWidgetItem *chapter = tree_->addChapter(tr("Chapter %1").arg(tree_->topLevelItemCount() + 1),
                                                 Project::newId(), index);
    const QString sceneId = Project::newId();
    project_.sceneMarkdown.insert(sceneId, QString());
    QTreeWidgetItem *scene = tree_->addScene(chapter, tr("Scene 1"), sceneId);
    tree_->setCurrentItem(scene);
    markDirty();
    editor_->setFocus();
}

void MainWindow::renameCurrent()
{
    if (QTreeWidgetItem *item = tree_->currentItem()) {
        tree_->setFocus();
        tree_->editItem(item, 0);
    }
}

void MainWindow::editSynopsis()
{
    QTreeWidgetItem *item = tree_->currentItem();
    if (!item || ManuscriptTree::isChapter(item))
        return;
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(
        this, tr("Scene Synopsis"), tr("Synopsis for \"%1\":").arg(item->text(0)),
        item->data(0, ManuscriptTree::SynopsisRole).toString(), &ok);
    if (!ok)
        return;
    item->setData(0, ManuscriptTree::SynopsisRole, text);
    item->setToolTip(0, text);
    markDirty();
}

void MainWindow::deleteCurrent()
{
    QTreeWidgetItem *item = tree_->currentItem();
    if (!item)
        return;
    const bool chapter = ManuscriptTree::isChapter(item);
    const QString question = chapter
        ? tr("Delete the chapter \"%1\" and %2 in it?")
              .arg(item->text(0), counted(item->childCount(), tr("the %1 scene"), tr("the %1 scenes")))
        : tr("Delete the scene \"%1\"?").arg(item->text(0));
    const auto answer = QMessageBox::question(
        this, tr("Delete"), question + tr("\n\nThe files are moved to the project's .trash folder."));
    if (answer == QMessageBox::Yes)
        removeItem(item);
}

void MainWindow::removeItem(QTreeWidgetItem *item)
{
    if (!item)
        return;
    const bool chapter = ManuscriptTree::isChapter(item);
    QStringList sceneIds;
    if (chapter) {
        for (int i = 0; i < item->childCount(); ++i)
            sceneIds << ManuscriptTree::idOf(item->child(i));
    } else {
        sceneIds << ManuscriptTree::idOf(item);
    }

    if (sceneIds.contains(currentSceneId_)) {
        editor_->setDocument(emptyDoc_);
        editor_->setReadOnly(true);
        currentSceneId_.clear();
    }
    for (const QString &id : std::as_const(sceneIds)) {
        project_.trashScene(id);
        delete docs_.take(id);
        cursorPositions_.remove(id);
    }
    delete item;
    markDirty();
    updateWordStatus();
    refreshSnapshots();
}

void MainWindow::showTreeContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    const bool onItem = tree_->itemAt(pos) != nullptr;
    menu.addAction(tr("New Scene"), this, &MainWindow::newScene);
    menu.addAction(tr("New Chapter"), this, &MainWindow::newChapter);
    if (onItem) {
        menu.addSeparator();
        menu.addAction(tr("Rename"), this, &MainWindow::renameCurrent);
        menu.addAction(tr("Edit Synopsis…"), this, &MainWindow::editSynopsis);
        menu.addAction(tr("Move Up"), this, [this] { tree_->moveCurrent(-1); });
        menu.addAction(tr("Move Down"), this, [this] { tree_->moveCurrent(1); });
        if (!ManuscriptTree::isChapter(tree_->itemAt(pos)))
            menu.addAction(tr("Take Snapshot…"), this, qOverload<>(&MainWindow::takeSnapshot));
        menu.addSeparator();
        menu.addAction(tr("Delete…"), this, &MainWindow::deleteCurrent);
    }
    menu.exec(tree_->viewport()->mapToGlobal(pos));
}

void MainWindow::toggleBold()
{
    editor_->setFontWeight(editor_->fontWeight() > QFont::Normal ? QFont::Normal : QFont::Bold);
}

void MainWindow::toggleItalic()
{
    editor_->setFontItalic(!editor_->fontItalic());
}

void MainWindow::applyFont()
{
    emptyDoc_->setDefaultFont(editorFont_);
    for (QTextDocument *doc : std::as_const(docs_))
        doc->setDefaultFont(editorFont_);
}

void MainWindow::changeFontSize(int delta)
{
    editorFont_.setPointSize(qBound(8, editorFont_.pointSize() + delta, 48));
    QSettings().setValue(QStringLiteral("editor/fontSize"), editorFont_.pointSize());
    applyFont();
}

void MainWindow::chooseFont()
{
    bool ok = false;
    const QFont chosen = QFontDialog::getFont(&ok, editorFont_, this, tr("Editor Font"));
    if (!ok)
        return;
    editorFont_ = chosen;
    QSettings settings;
    settings.setValue(QStringLiteral("editor/fontFamily"), chosen.family());
    settings.setValue(QStringLiteral("editor/fontSize"), chosen.pointSize());
    applyFont();
}

void MainWindow::setFocusMode(bool on)
{
    if (on == focusMode_ || (on && !hasProject_))
        return;
    focusMode_ = on;
    if (on) {
        treeDockWasVisible_ = treeDock_->isVisible();
        codexDockWasVisible_ = codexDock_->isVisible();
        resultsDockWasVisible_ = resultsDock_->isVisible();
        snapshotsDockWasVisible_ = snapshotsDock_->isVisible();
        wasMaximized_ = isMaximized();
        treeDock_->hide();
        codexDock_->hide();
        snapshotsDock_->hide();
        resultsDock_->hide();
        menuBar()->hide();
        showFullScreen();
        editor_->setColumnWidth(760);
        editor_->setFocus();
    } else {
        menuBar()->show();
        treeDock_->setVisible(treeDockWasVisible_);
        codexDock_->setVisible(codexDockWasVisible_);
        snapshotsDock_->setVisible(snapshotsDockWasVisible_);
        resultsDock_->setVisible(resultsDockWasVisible_);
        if (wasMaximized_)
            showMaximized();
        else
            showNormal();
        editor_->setColumnWidth(860);
    }
    escapeShortcut_->setEnabled(on);
    const QSignalBlocker blocker(focusAction_);
    focusAction_->setChecked(on);
}

namespace {

// "“Chapter draft” from 12/11/26, 15:30" or, without a label, "from 12/11/26, 15:30".
QString describeSnapshot(const Snapshot &snapshot)
{
    const QString when = QLocale().toString(snapshot.time.toLocalTime(), QLocale::ShortFormat);
    return snapshot.label.isEmpty() ? QObject::tr("from %1").arg(when)
                                    : QObject::tr("“%1” from %2").arg(snapshot.label, when);
}

}  // namespace

void MainWindow::refreshSnapshots()
{
    if (!hasProject_ || currentSceneId_.isEmpty()) {
        snapshots_->setScene(QString(), {});
        return;
    }
    QList<SnapshotsPanel::Entry> entries;
    for (const Snapshot &snapshot : project_.snapshots(currentSceneId_)) {
        QString text;
        project_.readSnapshot(snapshot, &text);
        entries.append({snapshot, Project::wordCount(text)});
    }
    const QTreeWidgetItem *item = tree_->itemForId(currentSceneId_);
    snapshots_->setScene(item ? item->text(0) : tr("Scene"), entries);
}

void MainWindow::takeSnapshot()
{
    if (!hasProject_ || currentSceneId_.isEmpty()) {
        statusBar()->showMessage(tr("Open a scene first."), 4000);
        return;
    }
    const QTreeWidgetItem *item = tree_->itemForId(currentSceneId_);
    bool ok = false;
    const QString label = QInputDialog::getText(
        this, tr("Take Snapshot"),
        tr("Label for the snapshot of \"%1\" (optional):").arg(item ? item->text(0) : tr("this scene")),
        QLineEdit::Normal, QString(), &ok);
    if (ok)
        snapshotCurrentScene(label);
}

bool MainWindow::snapshotCurrentScene(const QString &label)
{
    if (!hasProject_ || currentSceneId_.isEmpty()) {
        statusBar()->showMessage(tr("Open a scene first."), 4000);
        return false;
    }
    flushDocuments();  // the editor may hold text that is not in the model yet
    const QString id = currentSceneId_;
    const QString text = project_.sceneMarkdown.value(id);
    if (text.trimmed().isEmpty()) {
        statusBar()->showMessage(tr("The scene is empty, so there is nothing to keep."), 5000);
        return false;
    }
    const Snapshot latest = project_.snapshotWithText(id, text, true);
    if (latest.isValid()) {
        statusBar()->showMessage(
            tr("The scene has not changed since its latest snapshot (%1).").arg(describeSnapshot(latest)), 6000);
        return false;
    }
    QString error;
    if (!project_.saveSnapshot(id, text, label, nullptr, &error)) {
        QMessageBox::warning(this, tr("Take Snapshot"), tr("The snapshot could not be saved.\n\n%1").arg(error));
        return false;
    }
    refreshSnapshots();
    statusBar()->showMessage(tr("Snapshot saved"), 3000);
    return true;
}

void MainWindow::compareSnapshot(const Snapshot &snapshot)
{
    QString earlier;
    if (!project_.readSnapshot(snapshot, &earlier)) {
        QMessageBox::warning(this, tr("Compare"), tr("The snapshot file could not be read."));
        refreshSnapshots();
        return;
    }
    flushDocuments();
    const QTreeWidgetItem *item = tree_->itemForId(snapshot.sceneId);
    SnapshotCompareDialog dialog(item ? item->text(0) : tr("Scene"), describeSnapshot(snapshot), earlier,
                                 project_.sceneMarkdown.value(snapshot.sceneId), editorFont_, this);
    if (dialog.exec() == SnapshotCompareDialog::RestoreRequested)
        restoreSnapshot(snapshot);
}

void MainWindow::restoreSnapshot(const Snapshot &snapshot)
{
    if (!hasProject_ || snapshot.sceneId != currentSceneId_)
        return;
    QString text;
    if (!project_.readSnapshot(snapshot, &text)) {
        QMessageBox::warning(this, tr("Restore Snapshot"), tr("The snapshot file could not be read."));
        refreshSnapshots();
        return;
    }

    QMessageBox box(QMessageBox::Question, tr("Restore Snapshot"),
                    tr("Restore the snapshot %1?").arg(describeSnapshot(snapshot)),
                    QMessageBox::Yes | QMessageBox::Cancel, this);
    box.setDefaultButton(QMessageBox::Cancel);
    box.setInformativeText(tr("The text of the scene now is kept as a snapshot first, and Ctrl+Z undoes the restore."));
    if (box.exec() != QMessageBox::Yes)
        return;

    flushDocuments();
    const QString id = snapshot.sceneId;
    const QString now = project_.sceneMarkdown.value(id);
    if (now == text) {
        statusBar()->showMessage(tr("The scene already has the text of this snapshot."), 5000);
        return;
    }
    if (!now.trimmed().isEmpty() && !project_.snapshotWithText(id, now, false).isValid()) {
        const QString label = snapshot.label.isEmpty() ? tr("Before restore")
                                                        : tr("Before restoring “%1”").arg(snapshot.label);
        QString error;
        if (!project_.saveSnapshot(id, now, label, nullptr, &error)) {
            QMessageBox::warning(this, tr("Restore Snapshot"),
                                 tr("The text now in the scene could not be saved as a snapshot, so nothing was "
                                    "restored.\n\n%1").arg(error));
            return;
        }
    }

    // One edit, so a single Ctrl+Z brings the earlier text back, bold and italic included.
    QTextDocument *doc = documentFor(id);
    QTextDocument restored;
    MarkdownIO::fromMarkdown(&restored, text);
    EditorWidget::prepareDocument(&restored, editorFont_);
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    cursor.select(QTextCursor::Document);
    cursor.insertFragment(QTextDocumentFragment(&restored));
    cursor.endEditBlock();

    QTextCursor start(doc);
    editor_->setTextCursor(start);
    cursorPositions_[id] = 0;
    editor_->setFocus();
    refreshSnapshots();
    statusBar()->showMessage(tr("Restored the snapshot %1. Ctrl+Z undoes it.").arg(describeSnapshot(snapshot)), 8000);
}

void MainWindow::deleteSnapshot(const Snapshot &snapshot)
{
    const auto answer = QMessageBox::question(
        this, tr("Delete Snapshot"),
        tr("Delete the snapshot %1?").arg(describeSnapshot(snapshot))
            + tr("\n\nThe file is moved to the project's .trash folder."));
    if (answer != QMessageBox::Yes)
        return;
    if (!project_.trashSnapshot(snapshot))
        QMessageBox::warning(this, tr("Delete Snapshot"), tr("The snapshot file could not be moved."));
    refreshSnapshots();
}

bool MainWindow::validSearch(QRegularExpression *re, bool report)
{
    QString error;
    *re = Search::pattern(findBar_->options(), &error);
    if (!re->isValid()) {
        if (report)
            findBar_->setStatus(tr("Not a valid expression: %1").arg(error), true);
        return false;
    }
    return !re->pattern().isEmpty();
}

void MainWindow::showFindBar()
{
    if (!hasProject_)
        return;
    findBar_->show();
    const QTextCursor cursor = editor_->textCursor();
    if (cursor.hasSelection()) {
        const QString selected = cursor.selectedText();
        if (selected.size() <= 100 && !selected.contains(QChar::ParagraphSeparator)
            && !selected.contains(QChar::LineSeparator))
            findBar_->setQuery(selected);
    }
    findBar_->focusFind();
    updateFindHighlights();
}

void MainWindow::hideFindBar()
{
    findBar_->hide();
    editor_->setHighlights({});
    editor_->setFocus();
}

void MainWindow::selectRange(const Search::Match &match)
{
    QTextCursor cursor(editor_->document());
    cursor.setPosition(match.start);
    cursor.setPosition(match.start + match.length, QTextCursor::KeepAnchor);
    editor_->setTextCursor(cursor);
    editor_->ensureCursorVisible();
}

bool MainWindow::step(const Matcher &matcher, bool backward, bool *wrapped)
{
    if (wrapped)
        *wrapped = false;
    if (!hasProject_ || currentSceneId_.isEmpty())
        return false;

    const QTextCursor cursor = editor_->textCursor();
    const QList<Search::Match> here = matcher(editor_->document());
    if (backward) {
        for (int i = here.size() - 1; i >= 0; --i) {
            if (here.at(i).start < cursor.selectionStart()) {
                selectRange(here.at(i));
                return true;
            }
        }
    } else {
        for (const Search::Match &match : here) {
            if (match.start >= cursor.selectionEnd()) {
                selectRange(match);
                return true;
            }
        }
    }

    QStringList order;
    for (const ChapterNode &chapter : tree_->chapters())
        for (const SceneNode &scene : chapter.scenes)
            order << scene.id;
    const int count = order.size();
    const int index = qMax(0, order.indexOf(currentSceneId_));
    QTextDocument scratch;
    scratch.setUndoRedoEnabled(false);
    for (int offset = 1; offset < count; ++offset) {
        const int raw = backward ? index - offset : index + offset;
        const QString id = order.at(((raw % count) + count) % count);
        QTextDocument *doc = docs_.value(id);
        if (!doc) {
            const QString text = project_.sceneMarkdown.value(id);
            if (text.trimmed().isEmpty())
                continue;
            MarkdownIO::fromMarkdown(&scratch, text);
            doc = &scratch;
        }
        const QList<Search::Match> matches = matcher(doc);
        if (matches.isEmpty())
            continue;
        if (QTreeWidgetItem *item = tree_->itemForId(id))
            tree_->setCurrentItem(item);
        selectRange(backward ? matches.last() : matches.first());
        if (wrapped)
            *wrapped = raw < 0 || raw >= count;
        return true;
    }

    if (!here.isEmpty()) {
        selectRange(backward ? here.last() : here.first());
        if (wrapped)
            *wrapped = true;
        return true;
    }
    return false;
}

bool MainWindow::findStep(bool backward)
{
    QRegularExpression re;
    if (!validSearch(&re, true))
        return false;
    bool wrapped = false;
    const bool found = step([re](QTextDocument *doc) { return Search::findAll(doc, re); }, backward, &wrapped);
    if (!found) {
        findBar_->setStatus(tr("No matches"), true);
        return false;
    }
    updateFindHighlights(wrapped ? tr("continued from the other end of the manuscript") : QString());
    return true;
}

void MainWindow::findNext()
{
    if (!hasProject_)
        return;
    if (!findBar_->isVisible() && findBar_->options().query.isEmpty()) {
        showFindBar();
        return;
    }
    findStep(false);
}

void MainWindow::findPrevious()
{
    if (!hasProject_)
        return;
    if (!findBar_->isVisible() && findBar_->options().query.isEmpty()) {
        showFindBar();
        return;
    }
    findStep(true);
}

void MainWindow::updateFindHighlights(const QString &note)
{
    if (!hasProject_ || !findBar_->isVisible()) {
        editor_->setHighlights({});
        return;
    }
    QRegularExpression re;
    if (!validSearch(&re, true)) {
        editor_->setHighlights({});
        if (re.isValid())
            findBar_->setStatus(QString());
        return;
    }
    const QList<Search::Match> matches = Search::findAll(editor_->document(), re);
    QList<QPair<int, int>> ranges;
    ranges.reserve(matches.size());
    for (const Search::Match &match : matches)
        ranges.append({match.start, match.length});
    editor_->setHighlights(ranges);

    QString text = matches.isEmpty() ? tr("No matches in this scene") : tr("%1 in this scene").arg(counted(matches.size(), tr("%1 match"), tr("%1 matches")));
    if (!note.isEmpty())
        text += QStringLiteral(" — ") + note;
    findBar_->setStatus(text);
}

void MainWindow::replaceCurrent()
{
    QRegularExpression re;
    if (!hasProject_ || !validSearch(&re, true))
        return;
    const SearchOptions options = findBar_->options();
    const QTextCursor selection = editor_->textCursor();
    if (selection.hasSelection()) {
        const int start = selection.selectionStart();
        const int length = selection.selectionEnd() - start;
        for (const Search::Match &match : Search::findAll(editor_->document(), re)) {
            if (match.start != start || match.length != length)
                continue;
            Search::replaceMatches(editor_->document(), {match}, options);
            const int after = start + Search::expandReplacement(options.replacement, match.groups, options.regex).size();
            QTextCursor cursor(editor_->document());
            cursor.setPosition(after);
            editor_->setTextCursor(cursor);
            break;
        }
    }
    findStep(false);
}

void MainWindow::replaceAllInScene()
{
    QRegularExpression re;
    if (!hasProject_ || currentSceneId_.isEmpty() || !validSearch(&re, true))
        return;
    const int count = Search::replaceAll(editor_->document(), findBar_->options());
    updateFindHighlights();
    findBar_->setStatus(count == 0 ? tr("No matches in this scene")
                                   : tr("Replaced %1 in this scene. Ctrl+Z undoes it.")
                                         .arg(counted(count, tr("%1 match"), tr("%1 matches"))));
}

void MainWindow::replaceAllInManuscript()
{
    QRegularExpression re;
    if (!hasProject_ || !validSearch(&re, true))
        return;
    const SearchOptions options = findBar_->options();

    const QList<Search::Hit> hits = Search::findInScenes(tree_->chapters(), project_.sceneMarkdown, docs_, re, 0);
    QSet<QString> scenes;
    for (const Search::Hit &hit : hits)
        scenes.insert(hit.sceneId);
    if (hits.isEmpty()) {
        findBar_->setStatus(tr("No matches in the manuscript"), true);
        return;
    }

    QMessageBox box(QMessageBox::Question, tr("Replace in Manuscript"),
                    tr("Replace %1 in %2?").arg(counted(hits.size(), tr("%1 match"), tr("%1 matches")),
                                                counted(scenes.size(), tr("%1 scene"), tr("%1 scenes"))),
                    QMessageBox::Yes | QMessageBox::Cancel, this);
    box.setDefaultButton(QMessageBox::Cancel);
    box.setInformativeText(tr("Everything is saved first, and a snapshot of each scene that changes is kept, so "
                              "you can compare and restore the earlier text. Scenes you have not opened cannot "
                              "be undone with Ctrl+Z."));
    if (box.exec() != QMessageBox::Yes)
        return;

    if (!saveAll())  // the copies below are taken from the files on disk
        return;
    const QString label = tr("Before Replace All: %1 → %2").arg(options.query, options.replacement);
    int snapshotsFailed = 0;
    const Search::ReplaceReport report = Search::replaceInScenes(
        tree_->chapters(), &project_.sceneMarkdown, docs_, options, [&](const QString &id) {
            const QString text = project_.sceneMarkdown.value(id);
            if (project_.snapshotWithText(id, text, false).isValid())
                return;
            if (!project_.saveSnapshot(id, text, label, nullptr, nullptr))
                ++snapshotsFailed;
        });

    for (const QString &id : report.sceneIds) {
        const QTextDocument *doc = docs_.value(id);
        tree_->setWordCount(id, Project::wordCount(doc ? doc->toPlainText() : project_.sceneMarkdown.value(id)));
    }
    updateWordStatus();
    saveAll();
    refreshSnapshots();
    updateFindHighlights();

    QString message = tr("Replaced %1 in %2. Each changed scene has a snapshot of its earlier text.")
                          .arg(counted(report.matches, tr("%1 match"), tr("%1 matches")),
                               counted(report.scenes, tr("%1 scene"), tr("%1 scenes")));
    if (snapshotsFailed > 0)
        message += tr(" A snapshot could not be saved for %1.")
                       .arg(counted(snapshotsFailed, tr("%1 scene"), tr("%1 scenes")));
    if (report.simplified > 0)
        message += tr(" Some bold or italic could not be stored in %1.")
                       .arg(counted(report.simplified, tr("%1 scene"), tr("%1 scenes")));
    findBar_->setStatus(message);
    statusBar()->showMessage(message, 10000);
}

void MainWindow::findAll()
{
    QRegularExpression re;
    if (!hasProject_ || !validSearch(&re, true)) {
        if (hasProject_ && !findBar_->options().query.isEmpty())
            return;
        findBar_->setStatus(tr("Type something to find"), true);
        return;
    }
    constexpr int kLimit = 5000;
    const QList<Search::Hit> hits = Search::findInScenes(tree_->chapters(), project_.sceneMarkdown, docs_, re, kLimit);
    resultsOptions_ = findBar_->options();
    results_->setHits(hits);
    if (hits.isEmpty()) {
        resultsDock_->hide();
        findBar_->setStatus(tr("No matches in the manuscript"), true);
        return;
    }
    resultsDock_->show();
    QString text = tr("%1 in %2").arg(counted(results_->hitCount(), tr("%1 match"), tr("%1 matches")),
                                      counted(results_->sceneCount(), tr("%1 scene"), tr("%1 scenes")));
    if (hits.size() >= kLimit)
        text += tr(" (the list stops at %1)").arg(kLimit);
    findBar_->setStatus(text);
}

void MainWindow::goToHit(const QString &sceneId, int ordinal)
{
    QTreeWidgetItem *item = tree_->itemForId(sceneId);
    if (!item)
        return;
    tree_->setCurrentItem(item);
    const QList<Search::Match> matches = Search::findAll(editor_->document(), Search::pattern(resultsOptions_));
    if (matches.isEmpty()) {
        statusBar()->showMessage(tr("That match has changed since the search. Run Find All again."), 6000);
        return;
    }
    selectRange(matches.at(qMin(ordinal, matches.size() - 1)));
    editor_->setFocus();
}

void MainWindow::showAbout()
{
    QString spelling;
    if (!spell_->hasBackend()) {
        spelling = tr("not available in this build (built without a spelling library)");
    } else {
        const int dictionaries = spell_->languages().size();
        const QString library = spell_->backendName();
        spelling = dictionaries == 0
            ? tr("%1 is present, but no dictionaries are installed").arg(library)
            : tr("%1, with %2 installed")
                  .arg(library, counted(dictionaries, tr("%1 dictionary"), tr("%1 dictionaries")));
    }
    AboutDialog dialog(QCoreApplication::applicationVersion(), spelling, this);
    dialog.exec();
}

void MainWindow::updateSpellActions()
{
    const bool available = spell_->hasBackend();
    const QString hint = available ? QString()
                                   : tr("Spell checking needs a spelling library (Enchant on Linux) and a dictionary. "
                                        "This copy of Novelist was built without one.");
    spellToggleAction_->setEnabled(available);
    spellToggleAction_->setToolTip(hint);
    for (QAction *action : std::as_const(spellProjectActions_)) {
        action->setEnabled(available && hasProject_);
        action->setToolTip(hint);
    }
}

void MainWindow::applySpellLanguage()
{
    const bool found = spell_->setLanguage(project_.language);
    if (!found && spell_->hasBackend() && spell_->enabled())
        statusBar()->showMessage(tr("No spelling dictionary for the language \"%1\" is installed. "
                                    "Choose another under Tools, Spelling Language.")
                                     .arg(project_.language),
                                 8000);
}

void MainWindow::chooseSpellLanguage(const QString &tag)
{
    if (!hasProject_)
        return;
    QString language = tag;
    language.replace(QLatin1Char('_'), QLatin1Char('-'));  // en_US becomes en-US, which is also what EPUB expects
    project_.language = language;
    spell_->setLanguage(tag);
    markDirty();
}

void MainWindow::rebuildSpellLanguageMenu()
{
    spellLanguageMenu_->clear();
    const QStringList tags = spell_->languages();
    if (tags.isEmpty()) {
        QAction *none = spellLanguageMenu_->addAction(tr("No dictionaries installed"));
        none->setEnabled(false);
        return;
    }
    auto *group = new QActionGroup(spellLanguageMenu_);
    for (const QString &tag : tags) {
        const QLocale locale(tag);
        QString name = tag;
        if (locale.language() != QLocale::C) {
            name = QLocale::languageToString(locale.language());
            if (tag.contains(QLatin1Char('_')))
                name += QStringLiteral(" (%1)").arg(QLocale::territoryToString(locale.territory()));
            name += QStringLiteral(" [%1]").arg(tag);
        }
        QAction *action = spellLanguageMenu_->addAction(name);
        action->setCheckable(true);
        action->setChecked(tag == spell_->language());
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, tag] { chooseSpellLanguage(tag); });
    }
}

bool MainWindow::spellStep(bool backward)
{
    if (!hasProject_)
        return false;
    if (!spell_->isActive()) {
        statusBar()->showMessage(!spell_->enabled()            ? tr("Spell checking is turned off")
                                     : spell_->language().isEmpty() ? tr("No spelling dictionary is loaded")
                                                                    : QString(),
                                 4000);
        return false;
    }
    const Matcher matcher = [this](QTextDocument *doc) {
        QList<Search::Match> found;
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            for (const SpellChecker::Span &span : spell_->misspellings(block.text()))
                found.append(Search::Match{block.position() + span.start, span.length, {}});
        }
        return found;
    };
    bool wrapped = false;
    if (!step(matcher, backward, &wrapped)) {
        statusBar()->showMessage(tr("No misspelled words"), 4000);
        return false;
    }
    if (wrapped)
        statusBar()->showMessage(tr("Continued from the other end of the manuscript"), 3000);
    return true;
}

void MainWindow::nextMisspelling()
{
    spellStep(false);
}

void MainWindow::previousMisspelling()
{
    spellStep(true);
}

void MainWindow::editDictionary()
{
    if (!hasProject_)
        return;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("dictionaryDialog"));
    dialog.setWindowTitle(tr("Project Dictionary"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(tr("Words the spell checker accepts in this project, such as names of characters "
                                "and places. You can also add a word from the right-click menu."));
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *list = new QListWidget;
    list->setObjectName(QStringLiteral("dictionaryList"));
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->addItems(spell_->personalWords());
    layout->addWidget(list);

    auto *addRow = new QHBoxLayout;
    auto *input = new QLineEdit;
    input->setPlaceholderText(tr("New word"));
    auto *addButton = new QPushButton(tr("Add"));
    auto *removeButton = new QPushButton(tr("Remove Selected"));
    addRow->addWidget(input, 1);
    addRow->addWidget(addButton);
    addRow->addWidget(removeButton);
    layout->addLayout(addRow);

    auto refill = [this, list] {
        list->clear();
        list->addItems(spell_->personalWords());
    };
    auto add = [this, input, refill] {
        spell_->addWord(input->text());
        input->clear();
        refill();
    };
    connect(addButton, &QPushButton::clicked, &dialog, add);
    connect(input, &QLineEdit::returnPressed, &dialog, add);
    connect(removeButton, &QPushButton::clicked, &dialog, [this, list, refill] {
        QStringList words;
        for (const QListWidgetItem *item : list->selectedItems())
            words << item->text();
        spell_->removeWords(words);
        refill();
    });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.resize(380, 420);
    dialog.exec();
}

void MainWindow::exportManuscript()
{
    if (!hasProject_)
        return;
    flushDocuments();
    syncModelFromTree();

    QSettings settings;
    const QString startDir = settings.value(QStringLiteral("export/dir"),
                                            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                                 .toString();
    const QString suggested = QDir(startDir).filePath(project_.title);
    QString selectedFilter;
    const QString filters = tr("EPUB e-book (*.epub);;PDF document (*.pdf);;Word document (*.docx);;"
                               "OpenDocument Text (*.odt);;HTML page (*.html);;Markdown (*.md)");
    QString path = QFileDialog::getSaveFileName(this, tr("Export Manuscript"), suggested, filters, &selectedFilter);
    if (path.isEmpty())
        return;

    Exporter::Format format;
    if (!Exporter::formatFromPath(path, &format)) {
        const QString suffix = selectedFilter.contains(QLatin1String("*.pdf")) ? QStringLiteral("pdf")
            : selectedFilter.contains(QLatin1String("*.docx"))                 ? QStringLiteral("docx")
            : selectedFilter.contains(QLatin1String("*.odt"))                  ? QStringLiteral("odt")
            : selectedFilter.contains(QLatin1String("*.html"))                 ? QStringLiteral("html")
            : selectedFilter.contains(QLatin1String("*.md"))                   ? QStringLiteral("md")
                                                                               : QStringLiteral("epub");
        path += QLatin1Char('.') + suffix;
        Exporter::formatFromPath(path, &format);
    }

    QString error;
    if (!Exporter::exportProject(project_, format, path, &error)) {
        QMessageBox::warning(this, tr("Export failed"), error);
        return;
    }
    settings.setValue(QStringLiteral("export/dir"), QFileInfo(path).absolutePath());
    statusBar()->showMessage(tr("Exported to %1").arg(path), 6000);
}
