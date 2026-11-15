#ifndef WEBPREVIEW_H
#define WEBPREVIEW_H

#include <QString>
#include <QWebEngineView>

// 基于 QtWebEngine 的预览后端
//
// 与 MarkdownPreview（QTextBrowser）共用 MarkdownRenderer 的解析结果，
// 但使用浏览器渲染，可完整支持 line-height、border-radius 等 CSS，
// 显示效果更接近 VNote。仅在构建时检测到 WebEngineWidgets 时编译。
class WebPreview : public QWebEngineView
{
    Q_OBJECT
public:
    explicit WebPreview(QWidget *parent = nullptr);

    void renderMarkdown(const QString &markdown, const QString &baseDir, bool dark);
    void setDarkTheme(bool dark);
    bool isDarkTheme() const;

    // 滚动到指定锚点（对应标题渲染出的 <a name="...">）
    void scrollToAnchor(const QString &anchor);

signals:
    void localFileRequested(const QString &filePath);

private:
    QString m_markdown;
    QString m_baseDir;
    bool m_dark = false;
};

#endif // WEBPREVIEW_H
