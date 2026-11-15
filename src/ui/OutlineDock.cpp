#include "ui/OutlineDock.h"

#include <QPair>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVector>

OutlineDock::OutlineDock(QWidget *parent)
    : QDockWidget(tr("大纲"), parent)
    , m_tree(new QTreeWidget(this))
{
    setObjectName(QStringLiteral("OutlineDock"));
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);

    m_tree->setHeaderHidden(true);
    m_tree->setRootIsDecorated(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    setWidget(m_tree);

    connect(m_tree, &QTreeWidget::itemClicked, this,
            [this](QTreeWidgetItem *item, int) {
                if (!item) return;
                const int line = item->data(0, Qt::UserRole).toInt();
                if (line > 0) emit headingActivated(line);
            });
}

void OutlineDock::setHeadings(const QList<MarkdownHeading> &headings)
{
    m_headings = headings;
    m_tree->clear();

    if (headings.isEmpty()) {
        auto *placeholder = new QTreeWidgetItem(m_tree);
        placeholder->setText(0, tr("（无标题）"));
        placeholder->setFlags(Qt::NoItemFlags);
        return;
    }

    QVector<QPair<int, QTreeWidgetItem *>> stack;
    for (const MarkdownHeading &heading : headings) {
        while (!stack.isEmpty() && stack.last().first >= heading.level) {
            stack.removeLast();
        }

        QTreeWidgetItem *parentItem = stack.isEmpty() ? nullptr : stack.last().second;
        auto *item = parentItem ? new QTreeWidgetItem(parentItem) : new QTreeWidgetItem(m_tree);
        item->setText(0, heading.text);
        item->setData(0, Qt::UserRole, heading.line);
        item->setToolTip(0, tr("%1（第 %2 行）").arg(heading.text).arg(heading.line));

        stack.append(qMakePair(heading.level, item));
    }

    m_tree->expandAll();
}

void OutlineDock::retranslateUi()
{
    setWindowTitle(tr("大纲"));
    setHeadings(m_headings);
}
