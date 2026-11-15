#ifndef MARKDOWNFILTERPROXYMODEL_H
#define MARKDOWNFILTERPROXYMODEL_H

#include <QSortFilterProxyModel>

// 知识库树过滤：只显示目录与 Markdown 文件，目录优先
class MarkdownFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit MarkdownFilterProxyModel(QObject *parent = nullptr);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;
};

#endif // MARKDOWNFILTERPROXYMODEL_H
