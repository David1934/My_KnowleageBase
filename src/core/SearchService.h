#ifndef SEARCHSERVICE_H
#define SEARCHSERVICE_H

#include <QFutureWatcher>
#include <QList>
#include <QObject>
#include <QString>

struct SearchResult
{
    QString filePath;
    int line = 0;
    QString preview;
};

struct SearchOutcome
{
    QList<SearchResult> results;
    int filesScanned = 0;
    bool truncated = false;
};

Q_DECLARE_METATYPE(SearchResult)
Q_DECLARE_METATYPE(QList<SearchResult>)

// 后台线程全文搜索
class SearchService : public QObject
{
    Q_OBJECT

public:
    explicit SearchService(QObject *parent = nullptr);

    bool isRunning() const;
    void search(const QString &rootPath,
                const QString &query,
                bool caseSensitive);

signals:
    void searchStarted();
    void resultsReady(const QList<SearchResult> &results);
    void searchFinished(int filesScanned, int matchesFound, bool truncated);

private:
    QFutureWatcher<SearchOutcome> m_watcher;

    static SearchOutcome runSearch(const QString &rootPath,
                                   const QString &query,
                                   bool caseSensitive);
};

#endif // SEARCHSERVICE_H
