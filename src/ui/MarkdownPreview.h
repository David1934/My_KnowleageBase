#ifndef MARKDOWNPREVIEW_H
#define MARKDOWNPREVIEW_H

#include <QTextBrowser>
#include <QUrl>

// Markdown 渲染预览，处理链接路由
class MarkdownPreview : public QTextBrowser
{
    Q_OBJECT

public:
    explicit MarkdownPreview(QWidget *parent = nullptr);

    void renderMarkdown(const QString &markdown, const QString &baseDir);
    void setDarkTheme(bool dark);
    bool isDarkTheme() const;

signals:
    void localFileRequested(const QString &filePath);

private slots:
    void onAnchorClicked(const QUrl &url);

private:
    QString m_markdown;
    QString m_baseDir;
    bool m_dark = false;
};

#endif // MARKDOWNPREVIEW_H
