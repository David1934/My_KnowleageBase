#include "core/MarkdownUtils.h"

#include "core/MarkdownRenderer.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

bool MarkdownUtils::isMarkdownFile(const QString &filePath)
{
    const QString suffix = QFileInfo(filePath).suffix();
    if (suffix.isEmpty()) return false;
    static const QStringList extensions = {
        QStringLiteral("md"),
        QStringLiteral("markdown"),
        QStringLiteral("mdown"),
        QStringLiteral("mkd")
    };
    for (const QString &ext : extensions) {
        if (suffix.compare(ext, Qt::CaseInsensitive) == 0) return true;
    }
    return false;
}

QString MarkdownUtils::displayTitle(const QString &filePath)
{
    const QFileInfo info(filePath);
    const QString base = info.completeBaseName();
    return base.isEmpty() ? info.fileName() : base;
}

QList<MarkdownHeading> MarkdownUtils::parseHeadings(const QString &markdown)
{
    // 与预览共用同一套块解析规则，保证大纲行号、标题文本与渲染结果一致
    return MarkdownRenderer::headings(markdown);
}

QString MarkdownUtils::stripInlineMarkdown(const QString &text)
{
    QString result = text;

    // 图片与链接：保留可见文本
    static const QRegularExpression imagePattern(QStringLiteral("!\\[([^\\]]*)\\]\\([^)]*\\)"));
    static const QRegularExpression linkPattern(QStringLiteral("\\[([^\\]]*)\\]\\([^)]*\\)"));
    result.replace(imagePattern, QStringLiteral("\\1"));
    result.replace(linkPattern, QStringLiteral("\\1"));

    // 行内代码：保留内容
    static const QRegularExpression codePattern(QStringLiteral("`([^`]*)`"));
    result.replace(codePattern, QStringLiteral("\\1"));

    // 粗体、斜体、删除线、高亮、上下标标记
    static const QRegularExpression emphasisPattern(
        QStringLiteral("(\\*\\*|__|~~|==|\\^|~|\\*|_)"));
    result.remove(emphasisPattern);

    // 转义字符：去掉反斜杠，保留字符本身
    static const QRegularExpression escapePattern(
        QStringLiteral("\\\\([\\\\`*{}\\[\\]()#+\\-.!_>])"));
    result.replace(escapePattern, QStringLiteral("\\1"));

    return result.simplified();
}
