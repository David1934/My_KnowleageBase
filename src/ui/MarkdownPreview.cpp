#include "ui/MarkdownPreview.h"

#include "core/MarkdownRenderer.h"
#include "core/MarkdownUtils.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>

MarkdownPreview::MarkdownPreview(QWidget *parent)
    : QTextBrowser(parent)
{
    setOpenLinks(false);
    setOpenExternalLinks(false);
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(16);

    connect(this, &QTextBrowser::anchorClicked,
            this, &MarkdownPreview::onAnchorClicked);

    setDarkTheme(false);
}

void MarkdownPreview::renderMarkdown(const QString &markdown, const QString &baseDir)
{
    m_markdown = markdown;
    m_baseDir = baseDir;

    QString normalizedDir = QDir::fromNativeSeparators(baseDir);
    if (!normalizedDir.endsWith(QLatin1Char('/'))) normalizedDir += QLatin1Char('/');

    const int scrollValue = verticalScrollBar()->value();

    QTextDocument *doc = document();
    doc->setBaseUrl(QUrl::fromLocalFile(normalizedDir));
    doc->setDefaultStyleSheet(MarkdownRenderer::styleSheet(m_dark));

    // 正文基准字号对齐 VNote（约 16px），仅放大不改小
    QFont bodyFont = doc->defaultFont();
    if (bodyFont.pointSizeF() > 0.0 && bodyFont.pointSizeF() < 11.0) {
        bodyFont.setPointSizeF(11.0);
        doc->setDefaultFont(bodyFont);
    }

    MarkdownRenderer::Options options;
    options.dark = m_dark;
    doc->setHtml(MarkdownRenderer::toHtml(markdown, options));

    // Qt 富文本不支持 line-height，这里统一按 150% 行距处理，接近 VNote 的疏朗排版
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        QTextBlockFormat format = block.blockFormat();
        format.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
        QTextCursor blockCursor(block);
        blockCursor.setBlockFormat(format);
    }
    cursor.endEditBlock();

    verticalScrollBar()->setValue(scrollValue);
}

void MarkdownPreview::setDarkTheme(bool dark)
{
    m_dark = dark;

    QPalette p = palette();
    const QColor baseColor = dark ? QColor(0x1e, 0x1e, 0x1e) : QColor(0xff, 0xff, 0xff);
    const QColor textColor = dark ? QColor(0xd4, 0xd4, 0xd4) : QColor(0x20, 0x21, 0x24);
    const QColor linkColor = dark ? QColor(0x6c, 0xb6, 0xff) : QColor(0x1a, 0x73, 0xe8);

    p.setColor(QPalette::Base, baseColor);
    p.setColor(QPalette::Text, textColor);
    p.setColor(QPalette::Link, linkColor);
    p.setColor(QPalette::LinkVisited, linkColor);
    setPalette(p);

    if (!m_markdown.isEmpty()) {
        renderMarkdown(m_markdown, m_baseDir);
    }
}

bool MarkdownPreview::isDarkTheme() const
{
    return m_dark;
}

void MarkdownPreview::onAnchorClicked(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();

    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")
        || scheme == QStringLiteral("mailto") || scheme == QStringLiteral("ftp")) {
        QDesktopServices::openUrl(url);
        return;
    }

    // 页内锚点，例如 #heading
    if (scheme.isEmpty() && url.path().isEmpty() && !url.fragment().isEmpty()) {
        scrollToAnchor(url.fragment());
        return;
    }

    QUrl resolved = url;
    if (resolved.isRelative()) {
        resolved = document()->baseUrl().resolved(url);
    }

    if (resolved.isLocalFile()) {
        const QString localPath = resolved.toLocalFile();
        if (QFileInfo(localPath).exists() && MarkdownUtils::isMarkdownFile(localPath)) {
            emit localFileRequested(localPath);
            return;
        }
        QDesktopServices::openUrl(resolved);
        return;
    }

    QDesktopServices::openUrl(resolved);
}
