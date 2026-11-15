#ifndef FILETREEDOCK_H
#define FILETREEDOCK_H

#include <QDockWidget>
#include <QModelIndex>
#include <QPoint>

class QFileSystemModel;
class QTreeView;
class KnowledgeBase;
class MarkdownFilterProxyModel;

// 知识库目录树
class FileTreeDock : public QDockWidget
{
    Q_OBJECT

public:
    explicit FileTreeDock(QWidget *parent = nullptr);

    void setKnowledgeBase(KnowledgeBase *knowledgeBase);
    QString currentDirectory() const;
    void retranslateUi();

public slots:
    void createNoteInteractive();
    void createFolderInteractive();

signals:
    void noteOpenRequested(const QString &filePath);
    void noteRenamed(const QString &oldPath, const QString &newPath);
    void deleteRequested(const QString &path);
    void exportPdfRequested(const QString &path);

private slots:
    void onDoubleClicked(const QModelIndex &index);
    void showContextMenu(const QPoint &pos);
    void renameCurrent();
    void deleteCurrent();
    void revealCurrent();

private:
    QModelIndex currentSourceIndex() const;
    QString targetDirectory() const;
    void setRootPath(const QString &rootPath);
    bool isRootIndex(const QModelIndex &sourceIndex) const;

    QTreeView *m_tree;
    QFileSystemModel *m_model;
    MarkdownFilterProxyModel *m_proxy;
    KnowledgeBase *m_kb = nullptr;
};

#endif // FILETREEDOCK_H
