// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "searchresults.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QHeaderView>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTextDocument>

namespace {

constexpr int kHtmlRole = Qt::UserRole + 10;
constexpr int kSceneRole = Qt::UserRole + 11;
constexpr int kOrdinalRole = Qt::UserRole + 12;

class HitDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QString html = index.data(kHtmlRole).toString();
        if (html.isEmpty()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        opt.text.clear();
        const QWidget *widget = opt.widget;
        QStyle *style = widget ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

        QTextDocument doc;
        doc.setDefaultFont(opt.font);
        doc.setHtml(html);
        painter->save();
        painter->translate(opt.rect.topLeft());
        painter->setClipRect(QRect(QPoint(0, 0), opt.rect.size()));
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text, opt.palette.color(
            opt.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text));
        doc.documentLayout()->draw(painter, context);
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(size.height() + 2);
        return size;
    }
};

QString escaped(const QString &text)
{
    return text.toHtmlEscaped();
}

}  // namespace

SearchResults::SearchResults(QWidget *parent)
    : QTreeWidget(parent)
{
    setObjectName(QStringLiteral("searchResults"));
    setHeaderHidden(true);
    setRootIsDecorated(true);
    setUniformRowHeights(true);
    setItemDelegate(new HitDelegate(this));
    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        const QString scene = item->data(0, kSceneRole).toString();
        if (!scene.isEmpty() && item->parent())
            emit hitActivated(scene, item->data(0, kOrdinalRole).toInt());
        else if (!scene.isEmpty() && item->childCount() > 0)
            emit hitActivated(scene, 0);
    });
}

void SearchResults::setHits(const QList<Search::Hit> &hits)
{
    clear();
    hitCount_ = hits.size();
    sceneCount_ = 0;
    QTreeWidgetItem *sceneItem = nullptr;
    QString currentScene;
    int inScene = 0;
    auto finishScene = [&] {
        if (sceneItem)
            sceneItem->setText(0, sceneItem->text(0) + QStringLiteral(" (%1)").arg(inScene));
    };
    for (const Search::Hit &hit : hits) {
        if (!sceneItem || hit.sceneId != currentScene) {
            finishScene();
            currentScene = hit.sceneId;
            inScene = 0;
            ++sceneCount_;
            sceneItem = new QTreeWidgetItem(this, {QStringLiteral("%1 — %2").arg(hit.chapterTitle, hit.sceneTitle)});
            sceneItem->setData(0, kSceneRole, hit.sceneId);
            QFont bold = sceneItem->font(0);
            bold.setBold(true);
            sceneItem->setFont(0, bold);
        }
        ++inScene;
        auto *item = new QTreeWidgetItem(sceneItem);
        item->setData(0, kSceneRole, hit.sceneId);
        item->setData(0, kOrdinalRole, hit.ordinal);
        item->setData(0, kHtmlRole, escaped(hit.before) + QStringLiteral("<b>") + escaped(hit.text)
                                        + QStringLiteral("</b>") + escaped(hit.after));
    }
    finishScene();
    expandAll();
}
