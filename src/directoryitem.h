#pragma once
#include <QCollator>
#include <QHeaderView>
#include <QTreeWidget>

class DirectoryItem : public QTreeWidgetItem {
    const bool &foldersFirst;

  public:
    DirectoryItem(QTreeWidget *tree, bool isFolder, const bool &foldersFirst)
        : QTreeWidgetItem(tree, isFolder ? UserType : Type), foldersFirst(foldersFirst) {}

    bool operator<(const QTreeWidgetItem &other) const override {
        if (foldersFirst && type() != other.type()) {
            // Qt reverses the comparator for descending sorts. Keep the groups in place.
            const bool ascending =
                treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder;
            return (type() == UserType) == ascending;
        }
        int column = treeWidget()->sortColumn();
        if (column == 1 || column == 2) {
            auto left = data(column, Qt::UserRole).toULongLong();
            auto right = other.data(column, Qt::UserRole).toULongLong();
            if (left != right)
                return left < right;
        }
        static const QCollator collator = [] {
            QCollator c;
            c.setNumericMode(true);
            c.setCaseSensitivity(Qt::CaseInsensitive);
            return c;
        }();
        int comparison = collator.compare(text(0), other.text(0));
        return comparison ? comparison < 0 : text(0) < other.text(0);
    }
};
