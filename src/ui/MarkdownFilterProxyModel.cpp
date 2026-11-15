#include "ui/MarkdownFilterProxyModel.h"

#include "core/MarkdownUtils.h"

#include <QFileInfo>
#include <QFileSystemModel>

MarkdownFilterProxyModel::MarkdownFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);
}

bool MarkdownFilterProxyModel::filterAcceptsRow(int sourceRow,
                                                const QModelIndex &sourceParent) const
{
    auto *fsModel = qobject_cast<QFileSystemModel *>(sourceModel());
    if (!fsModel) return true;

    const QModelIndex index = fsModel->index(sourceRow, 0, sourceParent);
    if (!index.isValid()) return false;

    const QFileInfo info = fsModel->fileInfo(index);
    if (info.fileName().startsWith(QLatin1Char('.'))) return false;
    if (info.isDir()) return true;
    return MarkdownUtils::isMarkdownFile(info.filePath());
}

bool MarkdownFilterProxyModel::lessThan(const QModelIndex &left,
                                        const QModelIndex &right) const
{
    auto *fsModel = qobject_cast<QFileSystemModel *>(sourceModel());
    if (fsModel) {
        const QFileInfo leftInfo = fsModel->fileInfo(left);
        const QFileInfo rightInfo = fsModel->fileInfo(right);

        if (leftInfo.isDir() != rightInfo.isDir()) {
            return leftInfo.isDir();
        }
        return QString::localeAwareCompare(leftInfo.fileName(), rightInfo.fileName()) < 0;
    }
    return QSortFilterProxyModel::lessThan(left, right);
}
