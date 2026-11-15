#include "core/SearchService.h"

#include "core/MarkdownUtils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFuture>
#include <QtConcurrent/QtConcurrentRun>

namespace {

const int kMaxResults = 1000;
const qint64 kMaxFileSize = 5LL * 1024 * 1024;
const int kPreviewLength = 160;

void scanDirectory(const QString &dirPath,
                   const QString &query,
                   bool caseSensitive,
                   SearchOutcome *outcome)
{
    if (outcome->results.size() >= kMaxResults) {
        outcome->truncated = true;
        return;
    }

    const QDir dir(dirPath);
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    const Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;

    for (const QFileInfo &entry : entries) {
        if (outcome->results.size() >= kMaxResults) {
            outcome->truncated = true;
            return;
        }
        if (entry.fileName().startsWith(QLatin1Char('.'))) continue;

        if (entry.isDir()) {
            scanDirectory(entry.absoluteFilePath(), query, caseSensitive, outcome);
            continue;
        }

        if (!MarkdownUtils::isMarkdownFile(entry.absoluteFilePath())) continue;
        if (entry.size() > kMaxFileSize) continue;

        QFile file(entry.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly)) continue;

        const QString text = QString::fromUtf8(file.readAll());
        ++outcome->filesScanned;

        const QStringList lines = text.split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i) {
            if (!lines.at(i).contains(query, cs)) continue;

            SearchResult result;
            result.filePath = entry.absoluteFilePath();
            result.line = i + 1;
            result.preview = lines.at(i).simplified();
            if (result.preview.size() > kPreviewLength) {
                result.preview = result.preview.left(kPreviewLength) + QStringLiteral("...");
            }
            outcome->results.append(result);

            if (outcome->results.size() >= kMaxResults) {
                outcome->truncated = true;
                return;
            }
        }
    }
}

} // namespace

SearchService::SearchService(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<SearchResult>("SearchResult");
    qRegisterMetaType<QList<SearchResult>>("QList<SearchResult>");

    connect(&m_watcher, &QFutureWatcher<SearchOutcome>::finished, this, [this]() {
        const SearchOutcome outcome = m_watcher.result();
        emit resultsReady(outcome.results);
        emit searchFinished(outcome.filesScanned, outcome.results.size(), outcome.truncated);
    });
}

bool SearchService::isRunning() const
{
    return m_watcher.isRunning();
}

void SearchService::search(const QString &rootPath,
                           const QString &query,
                           bool caseSensitive)
{
    const QString trimmedQuery = query.trimmed();
    if (trimmedQuery.isEmpty() || rootPath.isEmpty() || m_watcher.isRunning()) return;

    emit searchStarted();
    const QFuture<SearchOutcome> future =
        QtConcurrent::run(&SearchService::runSearch, rootPath, trimmedQuery, caseSensitive);
    m_watcher.setFuture(future);
}

SearchOutcome SearchService::runSearch(const QString &rootPath,
                                       const QString &query,
                                       bool caseSensitive)
{
    SearchOutcome outcome;
    if (!QFileInfo(rootPath).isDir()) return outcome;
    scanDirectory(rootPath, query, caseSensitive, &outcome);
    return outcome;
}
