#ifndef KNOWLEDGEBASE_H
#define KNOWLEDGEBASE_H

#include <QObject>
#include <QString>

// 知识库服务：管理根目录生命周期与受控文件操作
class KnowledgeBase : public QObject
{
    Q_OBJECT

public:
    explicit KnowledgeBase(QObject *parent = nullptr);

    bool open(const QString &rootPath, QString *errorMessage = nullptr);
    void close();
    bool isOpen() const;
    QString rootPath() const;
    QString name() const;

    bool createNote(const QString &parentDir,
                    const QString &baseName,
                    QString *createdPath = nullptr,
                    QString *errorMessage = nullptr);
    bool createFolder(const QString &parentDir,
                      const QString &baseName,
                      QString *createdPath = nullptr,
                      QString *errorMessage = nullptr);
    bool renameEntry(const QString &path,
                     const QString &newName,
                     QString *newPath = nullptr,
                     QString *errorMessage = nullptr);
    bool deleteEntry(const QString &path, QString *errorMessage = nullptr);

    // 目标路径是否位于当前知识库根目录内（含根目录本身）
    bool isInsideRoot(const QString &path) const;

    static bool loadTextFile(const QString &filePath,
                             QString *text,
                             QString *errorMessage = nullptr);
    static bool saveTextFile(const QString &filePath,
                             const QString &text,
                             QString *errorMessage = nullptr);
    static QString uniqueChildPath(const QString &parentDir,
                                   const QString &baseName,
                                   const QString &suffix);

signals:
    void opened(const QString &rootPath);
    void closed();

private:
    static QString sanitizeName(const QString &name, const QString &fallback);
    bool validateParentDir(const QString &parentDir, QString *errorMessage) const;

    QString m_rootPath;
};

#endif // KNOWLEDGEBASE_H
