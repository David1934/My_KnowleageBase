#ifndef SEARCHDOCK_H
#define SEARCHDOCK_H

#include "core/SearchService.h"

#include <QDockWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class KnowledgeBase;

// 全文搜索面板
class SearchDock : public QDockWidget
{
    Q_OBJECT

public:
    explicit SearchDock(QWidget *parent = nullptr);

    void setKnowledgeBase(KnowledgeBase *knowledgeBase);
    void focusQuery();
    void retranslateUi();

signals:
    void searchResultActivated(const QString &filePath, int line);

private slots:
    void startSearch();
    void onResultsReady(const QList<SearchResult> &results);
    void onSearchFinished(int filesScanned, int matchesFound, bool truncated);

private:
    void updateSummary(int filesScanned, int matchesFound, bool truncated);

    SearchService *m_service;
    KnowledgeBase *m_kb = nullptr;
    QLineEdit *m_queryEdit;
    QCheckBox *m_caseCheck;
    QPushButton *m_searchButton;
    QLabel *m_summary;
    QListWidget *m_results;
    bool m_hasSearched = false;
    int m_lastFilesScanned = 0;
    int m_lastMatchesFound = 0;
    bool m_lastTruncated = false;
};

#endif // SEARCHDOCK_H
