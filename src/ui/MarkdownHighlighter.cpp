#include "ui/MarkdownHighlighter.h"

#include <QFont>
#include <QRegularExpression>
#include <QTextDocument>

namespace {

// 围栏代码块状态：0 普通文本，1 代码块内
enum BlockState
{
    NormalState = 0,
    CodeFenceState = 1
};

const QRegularExpression &headingPattern()
{
    static const QRegularExpression pattern(QStringLiteral("^ {0,3}#{1,6}(\\s|$)"));
    return pattern;
}

const QRegularExpression &fencePattern()
{
    static const QRegularExpression pattern(QStringLiteral("^ {0,3}(```+|~~~+)"));
    return pattern;
}

} // namespace

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document)
{
    m_headingFormat.setFontWeight(QFont::Bold);
}

void MarkdownHighlighter::highlightBlock(const QString &text)
{
    // 代码块内的 # 不是标题，先用行状态跳过
    bool inFence = (previousBlockState() == CodeFenceState);
    if (fencePattern().match(text).hasMatch()) inFence = !inFence;
    setCurrentBlockState(inFence ? CodeFenceState : NormalState);

    if (inFence) return;
    if (!headingPattern().match(text).hasMatch()) return;

    setFormat(0, text.length(), m_headingFormat);
}
