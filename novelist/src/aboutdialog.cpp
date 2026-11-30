// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "aboutdialog.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

AboutDialog::AboutDialog(const QString &version, const QString &spellingStatus, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("aboutDialog"));
    setWindowTitle(tr("About Novelist"));
    resize(620, 680);

    browser_ = new QTextBrowser;
    browser_->setObjectName(QStringLiteral("aboutText"));
    browser_->setOpenLinks(false);
    browser_->setHtml(html(version, spellingStatus));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    buttons->button(QDialogButtonBox::Close)->setDefault(true);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(browser_);
    layout->addWidget(buttons);
}

QString AboutDialog::text() const
{
    return browser_->toPlainText();
}

QString AboutDialog::html(const QString &version, const QString &spellingStatus)
{
    const QString intro = tr(
        "<h2>Novelist %1</h2>"
        "<p>A native application for writing novels on Linux and Windows, built with Qt 6 and C++17. Novelist "
        "keeps a book as a folder of plain Markdown files, so the manuscript stays readable in any editor and "
        "works with git and ordinary backups.</p>");

    const QString writing = tr(
        "<h3>Writing</h3>"
        "<ul>"
        "<li>A distraction-free editor with a centered text column, bold and italic, and a font and size of your "
        "choice.</li>"
        "<li>Typewriter scrolling (Ctrl+T) keeps the line you are writing in the middle of the window.</li>"
        "<li>Focus mode (F11) hides everything except the text. Esc leaves it.</li>"
        "<li>Autosave runs five seconds after a change. Ctrl+S saves at once.</li>"
        "</ul>");

    const QString organizing = tr(
        "<h3>Organizing</h3>"
        "<ul>"
        "<li>The manuscript is a tree of chapters and scenes. Drag items to reorder them, or use Alt+Up and "
        "Alt+Down. Each scene and chapter shows its word count, and the status bar shows the total.</li>"
        "<li>Every scene can carry a synopsis, which appears as a tooltip in the tree.</li>"
        "<li>The codex holds entries for characters, places, and notes, each with a name and a free-form "
        "description.</li>"
        "<li>Project Properties sets the title, the author, and the language of the book.</li>"
        "</ul>");

    const QString revising = tr(
        "<h3>Revising</h3>"
        "<ul>"
        "<li><b>Find and replace</b> (Ctrl+F and Ctrl+H) works in the open scene or in the whole manuscript, with "
        "options for case, whole words, and regular expressions. Ctrl+Shift+F lists every match in the manuscript. "
        "Replace All in Manuscript saves first and takes a snapshot of every scene it changes.</li>"
        "<li><b>Spell checking</b> underlines unknown words as you type, offers suggestions in the context menu, and "
        "keeps a dictionary of character names and invented words for each project. F7 and Shift+F7 move to the "
        "next and previous misspelled word. Dictionaries come from the system, through Enchant on Linux and the "
        "Windows spell checker on Windows, so any language installed on the computer is available.</li>"
        "<li><b>Scene snapshots</b> (Ctrl+Alt+S) keep a copy of a scene. Compare shows the words removed and added "
        "since the snapshot, and Restore brings the old text back. Restoring first keeps the current text as a new "
        "snapshot, and Ctrl+Z undoes the restore.</li>"
        "</ul>");

    const QString exporting = tr(
        "<h3>Exporting</h3>"
        "<p>File, Export Manuscript (Ctrl+E) writes EPUB, PDF, DOCX, ODT, HTML, or Markdown. All formats share one "
        "book style: a serif face with 1.5 line spacing, indented paragraphs, a title page, each chapter on a new "
        "page, and scene breaks printed as * * *. The PDF and DOCX have page numbers.</p>");

    const QString files = tr(
        "<h3>Your files</h3>"
        "<p>A project is an ordinary folder:</p>"
        "<ul>"
        "<li><tt>novel.json</tt> holds the title, author, language, the order of chapters and scenes, the codex "
        "index, and the project dictionary.</li>"
        "<li><tt>manuscript/</tt> holds one Markdown file per scene.</li>"
        "<li><tt>codex/</tt> holds one Markdown file per codex entry.</li>"
        "<li><tt>snapshots/</tt> holds the saved copies of each scene.</li>"
        "<li><tt>.trash/</tt> receives deleted scenes, codex entries, and snapshots, so a deletion can be undone by "
        "hand.</li>"
        "</ul>");

    const QString good = tr(
        "<h3>Good to know</h3>"
        "<ul>"
        "<li>Scenes keep paragraphs, headings, bold, italic, and line breaks. Lists, block quotes, code, links, and "
        "images in a scene file are flattened to plain paragraphs when the scene is edited and saved.</li>"
        "<li>Empty paragraphs are not stored, because Markdown cannot represent them.</li>"
        "<li>Text that looks like Markdown, such as <tt>1. Not a list</tt> or <tt>2*3*4</tt>, is saved so that it "
        "reads back as typed.</li>"
        "<li>Spell checking needs the Enchant library on Linux, or Windows 10 or later on Windows, and a "
        "dictionary for the language of the project. Without them, nothing is underlined.</li>"
        "</ul>");

    const QString license = tr(
        "<h3>License</h3>"
        "<p>Copyright © 2026 FrostclawPlays.</p>"
        "<p>Novelist is free software. You can redistribute it and modify it under the terms of the GNU General "
        "Public License as published by the Free Software Foundation, either version 3 of the License or, at your "
        "option, any later version. It is distributed in the hope that it will be useful, but without any "
        "warranty, without even the implied warranty of merchantability or fitness for a particular purpose.</p>"
        "<p>Novelist uses the Qt toolkit, available under the GNU Lesser General Public License version 3. On "
        "Linux it also uses the Enchant library, available under the GNU Lesser General Public License version "
        "2.1 or later.</p>"
        "<p>Source code and the full license text: github.com/FrostclawPlays/novelist</p>");

    const QString installation = tr(
        "<h3>This installation</h3>"
        "<p>Qt %1<br>Spell checking: %2</p>");

    return intro.arg(version.toHtmlEscaped()) + writing + organizing + revising + exporting + files + good
        + license
        + installation.arg(QString::fromLatin1(qVersion()).toHtmlEscaped(), spellingStatus.toHtmlEscaped());
}
