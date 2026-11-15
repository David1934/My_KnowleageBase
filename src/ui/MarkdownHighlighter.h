#ifndef MARKDOWNHIGHLIGHTER_H
#define MARKDOWNHIGHLIGHTER_H

#include <QSyntaxHighlighter>
#include <QTextCharFormat>

// 编辑器语法高亮：
// 把以 # / ## / ### ... 开头的 ATX 标题行显示为粗体，
// 便于在源码区快速辨认章节层级。
class MarkdownHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    explicit MarkdownHighlighter(QTextDocument *document);

protected:
    void highlightBlock(const QString &text) override;

private:
    QTextCharFormat m_headingFormat;
};

#endif // MARKDOWNHIGHLIGHTER_H
