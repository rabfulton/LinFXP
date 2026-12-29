#pragma once

#include <QApplication>
#include <QHeaderView>
#include <QMenu>
#include <QPainter>
#include <QScopedValueRollback>
#include <QSet>
#include <QStyleOptionHeader>
#include <QTreeWidget>

// The stylesheet reserves the last 24 pixels of each sortable header.
// Paint the arrow there with the current theme's foreground colour.
class DirectoryHeader : public QHeaderView {
  public:
    DirectoryHeader() : QHeaderView(Qt::Horizontal) {
        setObjectName("directoryHeader");
    }

  protected:
    void initStyleOptionForIndex(QStyleOptionHeader *option, int index) const override {
        QHeaderView::initStyleOptionForIndex(option, index);
        option->sortIndicator = QStyleOptionHeader::None;
    }

    void paintSection(QPainter *painter, const QRect &rect, int index) const override {
        QHeaderView::paintSection(painter, rect, index);
        if (!isSortIndicatorShown() || index != sortIndicatorSection())
            return;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(rect.right() - 11, rect.center().y());
        painter->setPen(QPen(window()->palette().color(QPalette::WindowText), 1.5, Qt::SolidLine,
                             Qt::RoundCap, Qt::RoundJoin));
        int dy = sortIndicatorOrder() == Qt::AscendingOrder ? 2 : -2;
        painter->drawPolyline(QPolygon{{-4, dy}, {0, -dy}, {4, dy}});
        painter->restore();
    }
};

// Keep every divider interactive. Until manually sized, the first column
// takes the space left after fitting the other columns to their contents.
class FileList : public QTreeWidget {
  public:
    explicit FileList(const QStringList &labels, bool directory = false) {
        if (directory)
            setHeader(new DirectoryHeader);
        setHeaderLabels(labels);
        setRootIsDecorated(false);
        setIndentation(0);
        setUniformRowHeights(true);
        setAlternatingRowColors(true);
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        auto h = header();
        h->setStretchLastSection(false);
        h->setSectionResizeMode(QHeaderView::Interactive);
        h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        h->setMinimumSectionSize(48);
        h->setResizeContentsPrecision(100);
        h->setToolTip("Drag a divider to resize, double-click to fit, or right-click to reset.");
        h->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(h, &QWidget::customContextMenuRequested, this, [this, h](const QPoint &point) {
            QMenu menu(this);
            menu.addAction("Reset automatic widths", this, [this] {
                manual.clear();
                fitColumns();
            });
            menu.exec(h->mapToGlobal(point));
        });
        connect(h, &QHeaderView::sectionResized, this, [this](int column) {
            if (fitting)
                return;
            manual.insert(column);
            // Moving the first column under a dragged divider would cancel
            // the pointer's movement. Preserve its width during manual layout.
            if (QApplication::mouseButtons() & Qt::LeftButton)
                manual.insert(0);
            fillFirstColumn();
        });
    }

    void fitColumns() {
        QScopedValueRollback guard(fitting, true);
        for (int col = 1; col < columnCount(); ++col) {
            if (manual.contains(col))
                continue;
            int content = sizeHintForColumn(col);
            // A long pair of server names should not crowd out the filename.
            if (!isSortingEnabled() && col == 1)
                content = qMin(content, qMax(150, viewport()->width() / 4));
            setColumnWidth(col, qMax(header()->sectionSizeHint(col), content));
        }
        fillFirstColumn();
    }

  protected:
    void resizeEvent(QResizeEvent *event) override {
        QTreeWidget::resizeEvent(event);
        fitColumns();
    }

  private:
    void fillFirstColumn() {
        if (manual.contains(0))
            return;
        QScopedValueRollback guard(fitting, true);
        int width = viewport()->width() - (header()->length() - columnWidth(0));
        setColumnWidth(0, qMax(120, width));
    }

    QSet<int> manual;
    bool fitting = false;
};
