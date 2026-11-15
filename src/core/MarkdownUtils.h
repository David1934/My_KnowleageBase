#ifndef MARKDOWNUTILS_H
#define MARKDOWNUTILS_H

#include <QList>
#include <QString>

// 标题解析结果（1 基行号）
struct MarkdownHeading
{
    int level = 1;
    QString text;
    int line = 1;
    QString anchor; // 与预览 HTML 中 <a name="..."> 一致的锚点
};

// 无状态 Markdown 工具方法
class MarkdownUtils
{
public:
    // 扩展名是否属于 Markdown 集合
    static bool isMarkdownFile(const QString &filePath);

    // 用于标签页/树节点显示的文件名（不含扩展名）
    static QString displayTitle(const QString &filePath);

    // 解析 ATX/Setext 标题，跳过代码块（与预览共用块解析器）
    static QList<MarkdownHeading> parseHeadings(const QString &markdown);

    // 去除标题中的行内 Markdown 标记
    static QString stripInlineMarkdown(const QString &text);
};

#endif // MARKDOWNUTILS_H
