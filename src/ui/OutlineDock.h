#ifndef OUTLINEDOCK_H
#define OUTLINEDOCK_H

#include "core/MarkdownUtils.h"

#include <QDockWidget>
#include <QList>

class QTreeWidget;
class QTreeWidgetItem;

// 标题大纲面板
class OutlineDock : public QDockWidget
{
    Q_OBJECT

public:
    explicit OutlineDock(QWidget *parent = nullptr);

    void setHeadings(const QList<MarkdownHeading> &headings);
    void retranslateUi();

signals:
    void headingActivated(int line);

private:
    QTreeWidget *m_tree;
    QList<MarkdownHeading> m_headings;
};

#endif // OUTLINEDOCK_H
