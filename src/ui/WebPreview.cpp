#include "ui/WebPreview.h"

#include "core/MarkdownRenderer.h"

#include <QDesktopServices>
#include <QDir>
#include <QUrl>
#include <QWebEnginePage>

#include <functional>

namespace {

// 导航策略：
// - 页内锚点（同文档不同 fragment）放行
// - 本地文件交给主程序打开（可同步编辑器）
// - http/https/mailto 交给系统浏览器
class PreviewPage : public QWebEnginePage
{
public:
    using Handler = std::function<bool(const QUrl &)>;

    explicit PreviewPage(Handler handler, QObject *parent = nullptr)
        : QWebEnginePage(parent)
        , m_handler(std::move(handler))
    {
    }

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override
    {
        if (type == QWebEnginePage::NavigationTypeLinkClicked && isMainFrame) {
            return m_handler(url);
        }
        return QWebEnginePage::acceptNavigationRequest(url, type, isMainFrame);
    }

private:
    Handler m_handler;
};

} // namespace

WebPreview::WebPreview(QWidget *parent)
    : QWebEngineView(parent)
{
    auto *page = new PreviewPage(
        [this](const QUrl &url) -> bool {
            if (url.scheme().isEmpty() || url.scheme() == QStringLiteral("about")) {
                return true;
            }
            if (url.scheme() == QStringLiteral("file")) {
                // 同一文档内的锚点跳转
                if (url.adjusted(QUrl::RemoveFragment)
                    == this->url().adjusted(QUrl::RemoveFragment)) {
                    return true;
                }
                emit localFileRequested(QDir::fromNativeSeparators(url.toLocalFile()));
                return false;
            }
            if (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https")
                || url.scheme() == QStringLiteral("mailto")) {
                QDesktopServices::openUrl(url);
                return false;
            }
            QDesktopServices::openUrl(url);
            return false;
        },
        this);
    setPage(page);
}

void WebPreview::renderMarkdown(const QString &markdown, const QString &baseDir, bool dark)
{
    m_markdown = markdown;
    m_baseDir = baseDir;
    m_dark = dark;

    MarkdownRenderer::Options options;
    options.dark = dark;

    const QString body = MarkdownRenderer::toHtml(markdown, options);
    const QString html = QStringLiteral(
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
        "<style>%1</style></head><body>%2</body></html>")
        .arg(MarkdownRenderer::webStyleSheet(dark), body);

    QString dir = baseDir;
    if (!dir.isEmpty() && !dir.endsWith(QLatin1Char('/'))) dir += QLatin1Char('/');
    setHtml(html, dir.isEmpty() ? QUrl() : QUrl::fromLocalFile(dir));
}

void WebPreview::scrollToAnchor(const QString &anchor)
{
    if (anchor.isEmpty()) return;

    QString literal = anchor;
    literal.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    literal.replace(QLatin1Char('\''), QStringLiteral("\\'"));

    page()->runJavaScript(
        QStringLiteral("(function(){var e=document.getElementsByName('%1')[0];"
                       "if(e){e.scrollIntoView();}})()")
            .arg(literal));
}

void WebPreview::setDarkTheme(bool dark)
{
    if (m_dark == dark) return;
    m_dark = dark;
    if (!m_markdown.isEmpty()) {
        renderMarkdown(m_markdown, m_baseDir, dark);
    }
}

bool WebPreview::isDarkTheme() const
{
    return m_dark;
}
