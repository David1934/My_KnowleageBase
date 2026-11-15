#ifndef MARKDOWNRENDERER_H
#define MARKDOWNRENDERER_H

#include "core/MarkdownUtils.h"

#include <QList>
#include <QString>

// Markdown -> HTML 渲染器
//
// 参考 VNote 使用的 markdown-it / CommonMark 解析行为，实现 Qt 富文本
// （QTextDocument）可承载的子集：标题、段落、引用、嵌套列表、任务列表、
// 围栏代码块（含轻量语法高亮）、GFM 表格、链接、图片（含尺寸语法）、
// 删除线、高亮、上下标、脚注等。
//
// 不包含“自动章节编号”：标题始终按原文显示，不追加 1. / 1.1 之类序号。
class MarkdownRenderer
{
public:
    struct Options
    {
        bool dark = false;          // 深色主题
        bool autoLineBreak = false; // 单个换行也换行（对应 markdown-it 的 breaks）
        bool codeHighlight = true;  // 代码块轻量语法高亮
    };

    // 生成可直接交给 QTextDocument::setHtml 的 HTML 片段
    // 注意：不使用 `= Options()` 默认实参，避免 GCC 对嵌套类
    // 默认成员初始化器的解析缺陷（constructor required before ...）。
    static QString toHtml(const QString &markdown);
    static QString toHtml(const QString &markdown, const Options &options);

    // 使用与 toHtml 相同的块解析规则提取标题
    static QList<MarkdownHeading> headings(const QString &markdown);

    // 供 QTextDocument::setDefaultStyleSheet 使用的样式表
    static QString styleSheet(bool dark);

    // 供 QWebEngineView 使用的完整网页样式表（支持完整 CSS）
    static QString webStyleSheet(bool dark);

private:
    MarkdownRenderer() = delete;
};

#endif // MARKDOWNRENDERER_H
