#include "ui/FileTreeDock.h"

#include "core/KnowledgeBase.h"
#include "core/MarkdownUtils.h"
#include "ui/MarkdownFilterProxyModel.h"

#include <QAction>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QTreeView>
#include <QUrl>

FileTreeDock::FileTreeDock(QWidget *parent)
    : QDockWidget(tr("知识库"), parent)
    , m_tree(new QTreeView(this))
    , m_model(new QFileSystemModel(this))
    , m_proxy(new MarkdownFilterProxyModel(this))
{
    setObjectName(QStringLiteral("FileTreeDock"));
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);

    m_model->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    m_model->setReadOnly(true);

    m_proxy->setSourceModel(m_model);

    m_tree->setModel(m_proxy);
    m_tree->setHeaderHidden(true);
    m_tree->setSortingEnabled(true);
    m_tree->sortByColumn(0, Qt::AscendingOrder);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setUniformRowHeights(true);
    m_tree->setAnimated(false);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    for (int column = 1; column < m_model->columnCount(); ++column) {
        m_tree->hideColumn(column);
    }
    setWidget(m_tree);

    connect(m_tree, &QTreeView::doubleClicked, this, &FileTreeDock::onDoubleClicked);
    connect(m_tree, &QTreeView::customContextMenuRequested,
            this, &FileTreeDock::showContextMenu);
}

void FileTreeDock::retranslateUi()
{
    setWindowTitle(tr("知识库"));
}

void FileTreeDock::setKnowledgeBase(KnowledgeBase *knowledgeBase)
{
    m_kb = knowledgeBase;
    if (!m_kb) {
        setRootPath(QString());
        return;
    }

    connect(m_kb, &KnowledgeBase::opened, this, &FileTreeDock::setRootPath);
    connect(m_kb, &KnowledgeBase::closed, this, [this]() { setRootPath(QString()); });

    if (m_kb->isOpen()) {
        setRootPath(m_kb->rootPath());
    }
}

void FileTreeDock::setRootPath(const QString &rootPath)
{
    if (rootPath.isEmpty()) {
        m_tree->setRootIndex(QModelIndex());
        m_model->setRootPath(QString());
        return;
    }

    m_model->setRootPath(rootPath);
    const QModelIndex sourceRoot = m_model->index(rootPath);
    m_tree->setRootIndex(m_proxy->mapFromSource(sourceRoot));
}

QString FileTreeDock::currentDirectory() const
{
    return targetDirectory();
}

QString FileTreeDock::targetDirectory() const
{
    const QModelIndex source = currentSourceIndex();
    if (!source.isValid()) {
        return m_kb ? m_kb->rootPath() : QString();
    }

    const QFileInfo info = m_model->fileInfo(source);
    return info.isDir() ? info.absoluteFilePath() : info.absolutePath();
}

QModelIndex FileTreeDock::currentSourceIndex() const
{
    const QModelIndex index = m_tree->currentIndex();
    if (!index.isValid()) return QModelIndex();
    return m_proxy->mapToSource(index);
}

bool FileTreeDock::isRootIndex(const QModelIndex &sourceIndex) const
{
    if (!m_kb || !m_kb->isOpen() || !sourceIndex.isValid()) return false;
    return sourceIndex == m_model->index(m_kb->rootPath());
}

void FileTreeDock::createNoteInteractive()
{
    if (!m_kb || !m_kb->isOpen()) return;

    const QString parentDir = targetDirectory();
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建笔记"),
                                               tr("笔记名称："),
                                               QLineEdit::Normal,
                                               tr("未命名"), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QString createdPath;
    QString errorMessage;
    if (!m_kb->createNote(parentDir, name, &createdPath, &errorMessage)) {
        QMessageBox::warning(this, tr("新建笔记"), errorMessage);
        return;
    }
    emit noteOpenRequested(createdPath);
}

void FileTreeDock::createFolderInteractive()
{
    if (!m_kb || !m_kb->isOpen()) return;

    const QString parentDir = targetDirectory();
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建文件夹"),
                                               tr("文件夹名称："),
                                               QLineEdit::Normal,
                                               tr("新建文件夹"), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QString createdPath;
    QString errorMessage;
    if (!m_kb->createFolder(parentDir, name, &createdPath, &errorMessage)) {
        QMessageBox::warning(this, tr("新建文件夹"), errorMessage);
    }
}

void FileTreeDock::onDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid()) return;

    const QModelIndex source = m_proxy->mapToSource(index);
    const QFileInfo info = m_model->fileInfo(source);
    if (info.isDir()) return;
    if (info.isFile() && MarkdownUtils::isMarkdownFile(info.filePath())) {
        emit noteOpenRequested(info.filePath());
    }
}

void FileTreeDock::showContextMenu(const QPoint &pos)
{
    const QModelIndex clickedIndex = m_tree->indexAt(pos);
    if (clickedIndex.isValid()) {
        m_tree->setCurrentIndex(clickedIndex);
    }

    const QModelIndex source = currentSourceIndex();
    const bool knowledgeBaseOpen = m_kb && m_kb->isOpen();
    const bool hasSelection = source.isValid() && !isRootIndex(source);

    QMenu menu(this);
    QAction *newNoteAction = menu.addAction(tr("新建笔记"));
    QAction *newFolderAction = menu.addAction(tr("新建文件夹"));
    menu.addSeparator();
    QAction *renameAction = menu.addAction(tr("重命名"));
    QAction *deleteAction = menu.addAction(tr("删除"));
    menu.addSeparator();
    QAction *exportPdfAction = menu.addAction(tr("导出为 PDF..."));
    menu.addSeparator();
    QAction *revealAction = menu.addAction(tr("在文件管理器中显示"));

    newNoteAction->setEnabled(knowledgeBaseOpen);
    newFolderAction->setEnabled(knowledgeBaseOpen);
    renameAction->setEnabled(knowledgeBaseOpen && hasSelection);
    deleteAction->setEnabled(knowledgeBaseOpen && hasSelection);
    exportPdfAction->setEnabled(knowledgeBaseOpen && source.isValid());
    revealAction->setEnabled(knowledgeBaseOpen && source.isValid());

    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (chosen == newNoteAction) {
        createNoteInteractive();
    } else if (chosen == newFolderAction) {
        createFolderInteractive();
    } else if (chosen == renameAction) {
        renameCurrent();
    } else if (chosen == deleteAction) {
        deleteCurrent();
    } else if (chosen == exportPdfAction) {
        emit exportPdfRequested(m_model->fileInfo(source).absoluteFilePath());
    } else if (chosen == revealAction) {
        revealCurrent();
    }
}

void FileTreeDock::renameCurrent()
{
    if (!m_kb || !m_kb->isOpen()) return;

    const QModelIndex source = currentSourceIndex();
    if (!source.isValid() || isRootIndex(source)) return;

    const QFileInfo info = m_model->fileInfo(source);
    bool ok = false;
    const QString newName = QInputDialog::getText(this, tr("重命名"),
                                                  tr("新名称："),
                                                  QLineEdit::Normal,
                                                  info.fileName(), &ok);
    if (!ok || newName.trimmed().isEmpty()) return;

    QString newPath;
    QString errorMessage;
    const QString oldPath = info.filePath();
    if (!m_kb->renameEntry(oldPath, newName, &newPath, &errorMessage)) {
        QMessageBox::warning(this, tr("重命名"), errorMessage);
        return;
    }
    emit noteRenamed(oldPath, newPath);
}

void FileTreeDock::deleteCurrent()
{
    const QModelIndex source = currentSourceIndex();
    if (!source.isValid() || isRootIndex(source)) return;
    emit deleteRequested(m_model->fileInfo(source).filePath());
}

void FileTreeDock::revealCurrent()
{
    const QModelIndex source = currentSourceIndex();
    if (!source.isValid()) return;

    const QFileInfo info = m_model->fileInfo(source);
    const QString targetPath = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(targetPath));
}
