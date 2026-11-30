// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "codexpanel.h"

#include <QAction>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace {

const int kIdRole = Qt::UserRole;

struct Category {
    const char *key;
    const char *plural;
    const char *defaultName;
};

const Category kCategories[] = {
    {"Character", QT_TRANSLATE_NOOP("CodexPanel", "Characters"), QT_TRANSLATE_NOOP("CodexPanel", "New character")},
    {"Place", QT_TRANSLATE_NOOP("CodexPanel", "Places"), QT_TRANSLATE_NOOP("CodexPanel", "New place")},
    {"Note", QT_TRANSLATE_NOOP("CodexPanel", "Notes"), QT_TRANSLATE_NOOP("CodexPanel", "New note")},
};

}  // namespace

CodexPanel::CodexPanel(QWidget *parent)
    : QWidget(parent)
{
    tree_ = new QTreeWidget;
    tree_->setHeaderHidden(true);
    tree_->setUniformRowHeights(true);

    addButton_ = new QToolButton;
    addButton_->setText(tr("Add"));
    addButton_->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(addButton_);
    for (const Category &category : kCategories) {
        QAction *action = menu->addAction(tr(category.defaultName));
        const QString key = QString::fromLatin1(category.key);
        const QString name = tr(category.defaultName);
        connect(action, &QAction::triggered, this, [this, key, name] {
            addEntry(key, name);
            nameEdit_->setFocus();
            nameEdit_->selectAll();
        });
    }
    addButton_->setMenu(menu);

    removeButton_ = new QPushButton(tr("Remove"));
    connect(removeButton_, &QPushButton::clicked, this, &CodexPanel::onRemoveClicked);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(addButton_);
    buttons->addWidget(removeButton_);
    buttons->addStretch();

    nameEdit_ = new QLineEdit;
    nameEdit_->setPlaceholderText(tr("Name"));
    bodyEdit_ = new QPlainTextEdit;
    bodyEdit_->setPlaceholderText(tr("Description, history, appearance, anything worth remembering…"));

    auto *detail = new QWidget;
    auto *detailLayout = new QVBoxLayout(detail);
    detailLayout->setContentsMargins(0, 0, 0, 0);
    detailLayout->addWidget(nameEdit_);
    detailLayout->addWidget(bodyEdit_);

    auto *splitter = new QSplitter(Qt::Vertical);
    splitter->addWidget(tree_);
    splitter->addWidget(detail);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addLayout(buttons);
    layout->addWidget(splitter, 1);

    connect(tree_, &QTreeWidget::currentItemChanged, this, [this] { onSelectionChanged(); });
    connect(nameEdit_, &QLineEdit::textEdited, this, &CodexPanel::onNameEdited);
    connect(nameEdit_, &QLineEdit::editingFinished, this, [this] {
        const QString id = currentId();
        if (!id.isEmpty())
            rebuildTree(id);
    });
    connect(bodyEdit_, &QPlainTextEdit::textChanged, this, &CodexPanel::onBodyEdited);

    rebuildTree();
}

int CodexPanel::indexOfId(const QString &id) const
{
    for (int i = 0; i < entries_.size(); ++i)
        if (entries_[i].id == id)
            return i;
    return -1;
}

QString CodexPanel::currentId() const
{
    const QTreeWidgetItem *item = tree_->currentItem();
    return (item && item->parent()) ? item->data(0, kIdRole).toString() : QString();
}

void CodexPanel::setEntries(const QList<CodexEntry> &entries)
{
    entries_ = entries;
    rebuildTree();
}

QString CodexPanel::addEntry(const QString &category, const QString &name)
{
    CodexEntry entry;
    entry.id = Project::newId();
    entry.category = category;
    entry.name = name;
    entries_.append(entry);
    rebuildTree(entry.id);
    emit changed();
    return entry.id;
}

void CodexPanel::removeEntry(const QString &id)
{
    const int index = indexOfId(id);
    if (index < 0)
        return;
    entries_.removeAt(index);
    rebuildTree();
    emit entryRemoved(id);
    emit changed();
}

void CodexPanel::rebuildTree(const QString &selectId)
{
    loading_ = true;
    const QSignalBlocker blocker(tree_);
    tree_->clear();

    QList<CodexEntry> sorted = entries_;
    std::sort(sorted.begin(), sorted.end(), [](const CodexEntry &a, const CodexEntry &b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });

    QTreeWidgetItem *toSelect = nullptr;
    for (const Category &category : kCategories) {
        const QString key = QString::fromLatin1(category.key);
        auto *top = new QTreeWidgetItem(tree_);
        top->setText(0, tr(category.plural));
        top->setFlags(Qt::ItemIsEnabled);
        QFont font = top->font(0);
        font.setBold(true);
        top->setFont(0, font);
        for (const CodexEntry &entry : std::as_const(sorted)) {
            if (entry.category != key)
                continue;
            auto *item = new QTreeWidgetItem(top);
            item->setText(0, entry.name);
            item->setData(0, kIdRole, entry.id);
            if (entry.id == selectId)
                toSelect = item;
        }
        top->setExpanded(true);
    }
    if (toSelect)
        tree_->setCurrentItem(toSelect);
    loading_ = false;
    onSelectionChanged();
}

void CodexPanel::onSelectionChanged()
{
    loading_ = true;
    const int index = indexOfId(currentId());
    const bool hasEntry = index >= 0;
    nameEdit_->setEnabled(hasEntry);
    bodyEdit_->setEnabled(hasEntry);
    removeButton_->setEnabled(hasEntry);
    if (hasEntry) {
        if (nameEdit_->text() != entries_[index].name)
            nameEdit_->setText(entries_[index].name);
        if (bodyEdit_->toPlainText() != entries_[index].body)
            bodyEdit_->setPlainText(entries_[index].body);
    } else {
        nameEdit_->clear();
        bodyEdit_->clear();
    }
    loading_ = false;
}

void CodexPanel::onNameEdited(const QString &text)
{
    if (loading_)
        return;
    const int index = indexOfId(currentId());
    if (index < 0)
        return;
    entries_[index].name = text;
    if (QTreeWidgetItem *item = tree_->currentItem())
        item->setText(0, text);
    emit changed();
}

void CodexPanel::onBodyEdited()
{
    if (loading_)
        return;
    const int index = indexOfId(currentId());
    if (index < 0)
        return;
    entries_[index].body = bodyEdit_->toPlainText();
    emit changed();
}

void CodexPanel::onRemoveClicked()
{
    const int index = indexOfId(currentId());
    if (index < 0)
        return;
    const auto answer = QMessageBox::question(
        this, tr("Remove entry"),
        tr("Remove \"%1\" from the codex?\n\nIts file is moved to the project's .trash folder.")
            .arg(entries_[index].name));
    if (answer == QMessageBox::Yes)
        removeEntry(entries_[index].id);
}
