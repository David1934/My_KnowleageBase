#include "ui/SearchDock.h"

#include "core/KnowledgeBase.h"

#include <QCheckBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

SearchDock::SearchDock(QWidget *parent)
    : QDockWidget(tr("搜索"), parent)
    , m_service(new SearchService(this))
    , m_queryEdit(new QLineEdit(this))
    , m_caseCheck(new QCheckBox(this))
    , m_searchButton(new QPushButton(this))
    , m_summary(new QLabel(this))
    , m_results(new QListWidget(this))
{
    setObjectName(QStringLiteral("SearchDock"));
    setAllowedAreas(Qt::BottomDockWidgetArea | Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);

    m_results->setAlternatingRowColors(true);

    auto *inputRow = new QHBoxLayout;
    inputRow->addWidget(m_queryEdit, 1);
    inputRow->addWidget(m_caseCheck);
    inputRow->addWidget(m_searchButton);

    auto *layout = new QVBoxLayout;
    layout->setContentsMargins(6, 6, 6, 6);
    layout->addLayout(inputRow);
    layout->addWidget(m_summary);
    layout->addWidget(m_results, 1);

    auto *container = new QWidget(this);
    container->setLayout(layout);
    setWidget(container);

    connect(m_searchButton, &QPushButton::clicked, this, &SearchDock::startSearch);
    connect(m_queryEdit, &QLineEdit::returnPressed, this, &SearchDock::startSearch);
    connect(m_service, &SearchService::searchStarted, this, [this]() {
        m_summary->setText(tr("搜索中..."));
    });
    connect(m_service, &SearchService::resultsReady, this, &SearchDock::onResultsReady);
    connect(m_service, &SearchService::searchFinished, this, &SearchDock::onSearchFinished);
    connect(m_results, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
                if (!item) return;
                const QString filePath = item->data(Qt::UserRole).toString();
                const int line = item->data(Qt::UserRole + 1).toInt();
                if (!filePath.isEmpty() && line > 0) {
                    emit searchResultActivated(filePath, line);
                }
            });

    retranslateUi();
}

void SearchDock::retranslateUi()
{
    setWindowTitle(tr("搜索"));
    m_caseCheck->setText(tr("区分大小写"));
    m_searchButton->setText(tr("搜索"));
    m_queryEdit->setPlaceholderText(tr("在知识库中搜索关键字..."));

    if (m_service->isRunning()) {
        m_summary->setText(tr("搜索中..."));
    } else if (m_hasSearched) {
        updateSummary(m_lastFilesScanned, m_lastMatchesFound, m_lastTruncated);
    } else {
        m_summary->setText(tr("尚未搜索"));
    }
}

void SearchDock::setKnowledgeBase(KnowledgeBase *knowledgeBase)
{
    m_kb = knowledgeBase;
}

void SearchDock::focusQuery()
{
    show();
    raise();
    m_queryEdit->setFocus();
    m_queryEdit->selectAll();
}

void SearchDock::startSearch()
{
    if (!m_kb || !m_kb->isOpen()) {
        m_summary->setText(tr("请先打开知识库"));
        return;
    }

    const QString query = m_queryEdit->text().trimmed();
    if (query.isEmpty()) {
        m_summary->setText(tr("请输入关键字"));
        return;
    }
    if (m_service->isRunning()) return;

    m_results->clear();
    m_searchButton->setEnabled(false);
    m_service->search(m_kb->rootPath(), query, m_caseCheck->isChecked());
}

void SearchDock::onResultsReady(const QList<SearchResult> &results)
{
    m_results->clear();
    for (const SearchResult &result : results) {
        const QString fileName = QFileInfo(result.filePath).fileName();
        auto *item = new QListWidgetItem(
            QStringLiteral("%1:%2  %3").arg(fileName).arg(result.line).arg(result.preview));
        item->setData(Qt::UserRole, result.filePath);
        item->setData(Qt::UserRole + 1, result.line);
        item->setToolTip(tr("%1\n第 %2 行\n%3")
                             .arg(result.filePath)
                             .arg(result.line)
                             .arg(result.preview));
        m_results->addItem(item);
    }
}

void SearchDock::onSearchFinished(int filesScanned, int matchesFound, bool truncated)
{
    m_hasSearched = true;
    m_lastFilesScanned = filesScanned;
    m_lastMatchesFound = matchesFound;
    m_lastTruncated = truncated;

    m_searchButton->setEnabled(true);
    updateSummary(filesScanned, matchesFound, truncated);
}

void SearchDock::updateSummary(int filesScanned, int matchesFound, bool truncated)
{
    QString text = tr("找到 %1 处匹配（扫描 %2 个文件）")
                       .arg(matchesFound)
                       .arg(filesScanned);
    if (truncated) {
        text += tr("，结果已截断");
    }
    m_summary->setText(text);
}
