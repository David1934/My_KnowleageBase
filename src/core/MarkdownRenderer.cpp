#include "core/MarkdownRenderer.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QVector>

namespace {

bool isSafeUrl(const QString &url);

struct Line
{
    QString text;
    int number = 0;
};

struct LinkRef
{
    QString destination;
    QString title;
};

struct Footnote
{
    QString id;
    QVector<Line> lines;
};

struct Block
{
    enum Type
    {
        Paragraph,
        Heading,
        CodeBlock,
        BlockQuote,
        List,
        ListItem,
        Table,
        ThematicBreak
    };

    Type type = Paragraph;
    int level = 0;
    int line = 0;
    QString text;
    QString anchor;
    QString info;
    QStringList code;
    QVector<Block> children; // 引用内容 / 列表项内容
    QVector<Block> items;    // 列表项

    bool ordered = false;
    int start = 1;
    bool loose = false;
    bool task = false;
    bool checked = false;

    QStringList header;
    QVector<int> aligns; // 0 左、1 中、2 右
    QVector<QStringList> rows;
};

bool isBlank(const QString &text)
{
    return text.trimmed().isEmpty();
}

int leadingSpaces(const QString &text)
{
    int count = 0;
    while (count < text.size() && text.at(count) == QLatin1Char(' ')) ++count;
    return count;
}

QString stripIndent(const QString &text, int count)
{
    int index = 0;
    while (index < count && index < text.size() && text.at(index) == QLatin1Char(' ')) {
        ++index;
    }
    return text.mid(index);
}

bool startsWithNoCase(const QString &text, int pos, const QString &needle)
{
    if (pos + needle.size() > text.size()) return false;
    return text.mid(pos, needle.size()).compare(needle, Qt::CaseInsensitive) == 0;
}

bool parseFenceStart(const QString &line, int *indent, QChar *marker,
                     int *markerLength, QString *info)
{
    const int spaces = leadingSpaces(line);
    if (spaces > 3) return false;

    const QString rest = line.mid(spaces);
    if (rest.size() < 3) return false;

    const QChar ch = rest.at(0);
    if (ch != QLatin1Char('`') && ch != QLatin1Char('~')) return false;

    int count = 0;
    while (count < rest.size() && rest.at(count) == ch) ++count;
    if (count < 3) return false;

    if (ch == QLatin1Char('`') && rest.mid(count).contains(QLatin1Char('`'))) {
        return false;
    }

    if (indent) *indent = spaces;
    if (marker) *marker = ch;
    if (markerLength) *markerLength = count;
    if (info) *info = rest.mid(count).trimmed();
    return true;
}

bool isFenceEnd(const QString &line, QChar marker, int markerLength)
{
    const int spaces = leadingSpaces(line);
    if (spaces > 3) return false;

    const QString rest = line.mid(spaces);
    int count = 0;
    while (count < rest.size() && rest.at(count) == marker) ++count;
    if (count < markerLength) return false;
    return rest.mid(count).trimmed().isEmpty();
}

const QRegularExpression &atxHeadingPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^ {0,3}(#{1,6})(?:[ ]+(.*))?[ ]*$"));
    return pattern;
}

const QRegularExpression &setextPattern()
{
    static const QRegularExpression pattern(QStringLiteral("^ {0,3}(=+|-+)[ ]*$"));
    return pattern;
}

const QRegularExpression &thematicBreakPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^ {0,3}(?:(?:\\*[ ]*){3,}|(?:-[ ]*){3,}|(?:_[ ]*){3,})$"));
    return pattern;
}

const QRegularExpression &listPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^( {0,3})([*+-]|\\d{1,9}[.)])( +)(.*)$"));
    return pattern;
}

const QRegularExpression &footnotePattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^ {0,3}\\[\\^([^\\]]+)\\]:[ ]*(.*)$"));
    return pattern;
}

const QRegularExpression &referencePattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^ {0,3}\\[([^\\]^]+)\\]:[ ]*(<[^>]*>|\\S+)(?:[ ]+[\"'(](.*)[\"')])?[ ]*$"));
    return pattern;
}

const QRegularExpression &tableDelimiterPattern()
{
    static const QRegularExpression pattern(QStringLiteral("^:?-+:?$"));
    return pattern;
}

QString trimTrailingHashes(const QString &text)
{
    QString result = text;
    static const QRegularExpression pattern(QStringLiteral("\\s+#+\\s*$"));
    result.remove(pattern);
    return result.trimmed();
}

QString escapeHtml(const QString &text)
{
    return text.toHtmlEscaped();
}

QString normalizeReferenceId(const QString &id)
{
    QString result = id.trimmed().toLower();
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    result.replace(whitespace, QStringLiteral(" "));
    return result;
}

QStringList splitTableRow(const QString &line)
{
    QString text = line.trimmed();
    if (text.startsWith(QLatin1Char('|'))) text.remove(0, 1);
    if (text.endsWith(QLatin1Char('|')) && !text.endsWith(QStringLiteral("\\|"))) {
        text.chop(1);
    }

    QStringList cells;
    QString current;
    bool escaped = false;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (escaped) {
            current.append(ch);
            escaped = false;
        } else if (ch == QLatin1Char('\\')) {
            current.append(ch);
            escaped = true;
        } else if (ch == QLatin1Char('|')) {
            cells.append(current.trimmed());
            current.clear();
        } else {
            current.append(ch);
        }
    }
    cells.append(current.trimmed());
    return cells;
}

bool parseTableDelimiter(const QString &line, QVector<int> *aligns)
{
    if (!line.contains(QLatin1Char('|'))) return false;

    const QStringList cells = splitTableRow(line);
    if (cells.isEmpty()) return false;

    QVector<int> result;
    for (const QString &cell : cells) {
        const QString value = cell.trimmed();
        if (!tableDelimiterPattern().match(value).hasMatch()) return false;

        int align = 0;
        if (value.startsWith(QLatin1Char(':')) && value.endsWith(QLatin1Char(':'))) {
            align = 1;
        } else if (value.endsWith(QLatin1Char(':'))) {
            align = 2;
        }
        result.append(align);
    }

    if (aligns) *aligns = result;
    return true;
}

bool isBlockStart(const QString &line)
{
    int indent = 0;
    QChar marker;
    int markerLength = 0;
    QString info;
    if (parseFenceStart(line, &indent, &marker, &markerLength, &info)) return true;
    if (atxHeadingPattern().match(line).hasMatch()) return true;
    if (thematicBreakPattern().match(line).hasMatch()) return true;
    if (listPattern().match(line).hasMatch()) return true;

    const int spaces = leadingSpaces(line);
    if (spaces <= 3 && line.mid(spaces).startsWith(QLatin1Char('>'))) return true;
    return false;
}

// 代码块轻量高亮 ------------------------------------------------------------

struct HighlightProfile
{
    bool lineCommentSlash = false;
    bool blockComment = false;
    bool lineCommentHash = false;
    bool singleQuote = false;
    bool doubleQuote = false;
    bool backtick = false;
    bool tripleQuote = false;
    QSet<QString> keywords;
};

QSet<QString> keywordSet(const QString &language)
{
    if (language == QLatin1String("cpp") || language == QLatin1String("c++")
        || language == QLatin1String("cxx")
        || language == QLatin1String("cc") || language == QLatin1String("c")
        || language == QLatin1String("h") || language == QLatin1String("hpp")
        || language == QLatin1String("objc")) {
        return {
            QStringLiteral("alignas"), QStringLiteral("alignof"), QStringLiteral("and"),
            QStringLiteral("asm"), QStringLiteral("auto"), QStringLiteral("bool"),
            QStringLiteral("break"), QStringLiteral("case"), QStringLiteral("catch"),
            QStringLiteral("char"), QStringLiteral("class"), QStringLiteral("const"),
            QStringLiteral("constexpr"), QStringLiteral("const_cast"), QStringLiteral("continue"),
            QStringLiteral("decltype"), QStringLiteral("default"), QStringLiteral("delete"),
            QStringLiteral("do"), QStringLiteral("double"), QStringLiteral("dynamic_cast"),
            QStringLiteral("else"), QStringLiteral("enum"), QStringLiteral("explicit"),
            QStringLiteral("extern"), QStringLiteral("false"), QStringLiteral("final"),
            QStringLiteral("float"), QStringLiteral("for"), QStringLiteral("friend"),
            QStringLiteral("goto"), QStringLiteral("if"), QStringLiteral("inline"),
            QStringLiteral("int"), QStringLiteral("long"), QStringLiteral("mutable"),
            QStringLiteral("namespace"), QStringLiteral("new"), QStringLiteral("noexcept"),
            QStringLiteral("nullptr"), QStringLiteral("operator"), QStringLiteral("override"),
            QStringLiteral("private"), QStringLiteral("protected"), QStringLiteral("public"),
            QStringLiteral("register"), QStringLiteral("reinterpret_cast"), QStringLiteral("return"),
            QStringLiteral("short"), QStringLiteral("signed"), QStringLiteral("sizeof"),
            QStringLiteral("static"), QStringLiteral("static_assert"), QStringLiteral("static_cast"),
            QStringLiteral("struct"), QStringLiteral("switch"), QStringLiteral("template"),
            QStringLiteral("this"), QStringLiteral("throw"), QStringLiteral("true"),
            QStringLiteral("try"), QStringLiteral("typedef"), QStringLiteral("typeid"),
            QStringLiteral("typename"), QStringLiteral("union"), QStringLiteral("unsigned"),
            QStringLiteral("using"), QStringLiteral("virtual"), QStringLiteral("void"),
            QStringLiteral("volatile"), QStringLiteral("wchar_t"), QStringLiteral("while")
        };
    }

    if (language == QLatin1String("python") || language == QLatin1String("py")) {
        return {
            QStringLiteral("False"), QStringLiteral("None"), QStringLiteral("True"),
            QStringLiteral("and"), QStringLiteral("as"), QStringLiteral("assert"),
            QStringLiteral("async"), QStringLiteral("await"), QStringLiteral("break"),
            QStringLiteral("class"), QStringLiteral("continue"), QStringLiteral("def"),
            QStringLiteral("del"), QStringLiteral("elif"), QStringLiteral("else"),
            QStringLiteral("except"), QStringLiteral("finally"), QStringLiteral("for"),
            QStringLiteral("from"), QStringLiteral("global"), QStringLiteral("if"),
            QStringLiteral("import"), QStringLiteral("in"), QStringLiteral("is"),
            QStringLiteral("lambda"), QStringLiteral("nonlocal"), QStringLiteral("not"),
            QStringLiteral("or"), QStringLiteral("pass"), QStringLiteral("raise"),
            QStringLiteral("return"), QStringLiteral("try"), QStringLiteral("while"),
            QStringLiteral("with"), QStringLiteral("yield")
        };
    }

    if (language == QLatin1String("js") || language == QLatin1String("javascript")
        || language == QLatin1String("ts") || language == QLatin1String("typescript")
        || language == QLatin1String("jsx") || language == QLatin1String("tsx")) {
        return {
            QStringLiteral("async"), QStringLiteral("await"), QStringLiteral("break"),
            QStringLiteral("case"), QStringLiteral("catch"), QStringLiteral("class"),
            QStringLiteral("const"), QStringLiteral("continue"), QStringLiteral("debugger"),
            QStringLiteral("default"), QStringLiteral("delete"), QStringLiteral("do"),
            QStringLiteral("else"), QStringLiteral("export"), QStringLiteral("extends"),
            QStringLiteral("false"), QStringLiteral("finally"), QStringLiteral("for"),
            QStringLiteral("from"), QStringLiteral("function"), QStringLiteral("if"),
            QStringLiteral("import"), QStringLiteral("in"), QStringLiteral("instanceof"),
            QStringLiteral("let"), QStringLiteral("new"), QStringLiteral("null"),
            QStringLiteral("of"), QStringLiteral("return"), QStringLiteral("static"),
            QStringLiteral("super"), QStringLiteral("switch"), QStringLiteral("this"),
            QStringLiteral("throw"), QStringLiteral("true"), QStringLiteral("try"),
            QStringLiteral("typeof"), QStringLiteral("undefined"), QStringLiteral("var"),
            QStringLiteral("void"), QStringLiteral("while"), QStringLiteral("yield")
        };
    }

    if (language == QLatin1String("json")) {
        return {QStringLiteral("true"), QStringLiteral("false"), QStringLiteral("null")};
    }

    if (language == QLatin1String("bash") || language == QLatin1String("sh")
        || language == QLatin1String("shell") || language == QLatin1String("zsh")) {
        return {
            QStringLiteral("if"), QStringLiteral("then"), QStringLiteral("else"),
            QStringLiteral("elif"), QStringLiteral("fi"), QStringLiteral("for"),
            QStringLiteral("while"), QStringLiteral("do"), QStringLiteral("done"),
            QStringLiteral("case"), QStringLiteral("esac"), QStringLiteral("function"),
            QStringLiteral("in"), QStringLiteral("select"), QStringLiteral("until"),
            QStringLiteral("break"), QStringLiteral("continue"), QStringLiteral("return"),
            QStringLiteral("export"), QStringLiteral("local"), QStringLiteral("readonly"),
            QStringLiteral("declare"), QStringLiteral("unset"), QStringLiteral("shift"),
            QStringLiteral("source"), QStringLiteral("echo"), QStringLiteral("cd"),
            QStringLiteral("exit")
        };
    }

    if (language == QLatin1String("cmake")) {
        return {
            QStringLiteral("if"), QStringLiteral("elseif"), QStringLiteral("else"),
            QStringLiteral("endif"), QStringLiteral("foreach"), QStringLiteral("endforeach"),
            QStringLiteral("while"), QStringLiteral("endwhile"), QStringLiteral("function"),
            QStringLiteral("endfunction"), QStringLiteral("macro"), QStringLiteral("endmacro"),
            QStringLiteral("set"), QStringLiteral("unset"), QStringLiteral("list"),
            QStringLiteral("string"), QStringLiteral("message"), QStringLiteral("include"),
            QStringLiteral("add_executable"), QStringLiteral("add_library"),
            QStringLiteral("target_link_libraries"), QStringLiteral("find_package"),
            QStringLiteral("return"), QStringLiteral("option"), QStringLiteral("project"),
            QStringLiteral("cmake_minimum_required"), QStringLiteral("install")
        };
    }

    return {};
}

HighlightProfile profileFor(const QString &language)
{
    HighlightProfile profile;
    profile.keywords = keywordSet(language);

    if (profile.keywords.isEmpty()) return profile;

    if (language == QLatin1String("python") || language == QLatin1String("py")) {
        profile.lineCommentHash = true;
        profile.singleQuote = true;
        profile.doubleQuote = true;
        profile.tripleQuote = true;
        return profile;
    }

    if (language == QLatin1String("bash") || language == QLatin1String("sh")
        || language == QLatin1String("shell") || language == QLatin1String("zsh")
        || language == QLatin1String("cmake")) {
        profile.lineCommentHash = true;
        profile.singleQuote = true;
        profile.doubleQuote = true;
        return profile;
    }

    if (language == QLatin1String("js") || language == QLatin1String("javascript")
        || language == QLatin1String("ts") || language == QLatin1String("typescript")
        || language == QLatin1String("jsx") || language == QLatin1String("tsx")) {
        profile.lineCommentSlash = true;
        profile.blockComment = true;
        profile.singleQuote = true;
        profile.doubleQuote = true;
        profile.backtick = true;
        return profile;
    }

    if (language == QLatin1String("json")) {
        profile.doubleQuote = true;
        return profile;
    }

    profile.lineCommentSlash = true;
    profile.blockComment = true;
    profile.singleQuote = true;
    profile.doubleQuote = true;
    return profile;
}

bool isIdentifierChar(QChar ch)
{
    return ch.isLetterOrNumber() || ch == QLatin1Char('_');
}

QString colorSpan(const QString &text, const QString &color)
{
    if (text.isEmpty()) return QString();
    return QStringLiteral("<span style=\"color:%1;\">%2</span>")
        .arg(color, escapeHtml(text));
}

QString highlightCode(const QString &code, const QString &rawLanguage, bool dark)
{
    QString language = rawLanguage.trimmed().toLower();
    if (language.startsWith(QLatin1Char('{'))) return escapeHtml(code);

    const HighlightProfile profile = profileFor(language);
    if (profile.keywords.isEmpty()) return escapeHtml(code);

    const QString keywordColor = dark ? QStringLiteral("#ff7b72") : QStringLiteral("#d73a49");
    const QString stringColor = dark ? QStringLiteral("#a5d6ff") : QStringLiteral("#032f62");
    const QString commentColor = dark ? QStringLiteral("#8b949e") : QStringLiteral("#6a737d");
    const QString numberColor = dark ? QStringLiteral("#79c0ff") : QStringLiteral("#005cc5");

    const int length = code.size();
    QString html;
    html.reserve(code.size() * 2);

    int index = 0;
    while (index < length) {
        const QChar ch = code.at(index);

        if (profile.lineCommentSlash && ch == QLatin1Char('/')
            && index + 1 < length && code.at(index + 1) == QLatin1Char('/')) {
            int end = code.indexOf(QLatin1Char('\n'), index);
            if (end < 0) end = length;
            html += colorSpan(code.mid(index, end - index), commentColor);
            index = end;
            continue;
        }

        if (profile.blockComment && ch == QLatin1Char('/')
            && index + 1 < length && code.at(index + 1) == QLatin1Char('*')) {
            int end = code.indexOf(QStringLiteral("*/"), index + 2);
            end = (end < 0) ? length : end + 2;
            html += colorSpan(code.mid(index, end - index), commentColor);
            index = end;
            continue;
        }

        if (profile.lineCommentHash && ch == QLatin1Char('#')) {
            int end = code.indexOf(QLatin1Char('\n'), index);
            if (end < 0) end = length;
            html += colorSpan(code.mid(index, end - index), commentColor);
            index = end;
            continue;
        }

        if (profile.tripleQuote && ch == QLatin1Char('"')
            && index + 2 < length && code.at(index + 1) == QLatin1Char('"')
            && code.at(index + 2) == QLatin1Char('"')) {
            int end = code.indexOf(QStringLiteral("\"\"\""), index + 3);
            end = (end < 0) ? length : end + 3;
            html += colorSpan(code.mid(index, end - index), stringColor);
            index = end;
            continue;
        }

        const bool isQuote = (ch == QLatin1Char('"') && profile.doubleQuote)
            || (ch == QLatin1Char('\'') && profile.singleQuote)
            || (ch == QLatin1Char('`') && profile.backtick);
        if (isQuote) {
            int end = index + 1;
            bool escaped = false;
            while (end < length) {
                const QChar c = code.at(end);
                if (escaped) {
                    escaped = false;
                } else if (c == QLatin1Char('\\')) {
                    escaped = true;
                } else if (c == ch) {
                    ++end;
                    break;
                } else if (c == QLatin1Char('\n') && ch != QLatin1Char('`')) {
                    break;
                }
                ++end;
            }
            html += colorSpan(code.mid(index, end - index), stringColor);
            index = end;
            continue;
        }

        if (ch.isDigit()) {
            int end = index + 1;
            while (end < length) {
                const QChar c = code.at(end);
                if (c.isLetterOrNumber() || c == QLatin1Char('.') || c == QLatin1Char('_')
                    || c == QLatin1Char('x') || c == QLatin1Char('X')) {
                    ++end;
                } else {
                    break;
                }
            }
            html += colorSpan(code.mid(index, end - index), numberColor);
            index = end;
            continue;
        }

        if (ch.isLetter() || ch == QLatin1Char('_')) {
            int end = index + 1;
            while (end < length && isIdentifierChar(code.at(end))) ++end;
            const QString word = code.mid(index, end - index);
            if (profile.keywords.contains(word)) {
                html += colorSpan(word, keywordColor);
            } else {
                html += escapeHtml(word);
            }
            index = end;
            continue;
        }

        if (ch == QLatin1Char('\n')) {
            html += QLatin1Char('\n');
        } else {
            html += escapeHtml(QString(ch));
        }
        ++index;
    }

    return html;
}

// 解析与渲染 ----------------------------------------------------------------

class Parser
{
public:
    Parser(const QString &markdown, const MarkdownRenderer::Options &options)
        : m_dark(options.dark)
        , m_autoLineBreak(options.autoLineBreak)
        , m_codeHighlight(options.codeHighlight)
        , m_lines(buildLines(markdown))
    {
        stripFrontMatter();
        extractDefinitions();
    }

    QString render();
    QList<MarkdownHeading> collectHeadings();

private:
    static QVector<Line> buildLines(const QString &markdown);
    void stripFrontMatter();
    void extractDefinitions();

    QVector<Block> parseBlocks(const QVector<Line> &lines, int begin, int end);
    Block parseList(const QVector<Line> &lines, int begin, int end, int *next);
    Block parseTable(const QVector<Line> &lines, int begin, int end, int *next);
    Block makeHeading(int level, const QString &text, int lineNumber);

    QString renderBlocks(const QVector<Block> &blocks, bool tight = false);
    QString renderBlock(const Block &block);
    QString renderList(const Block &block);
    QString renderTable(const Block &block);
    QString renderFootnotes();

    QString renderInline(const QString &text, bool allowLinks = true);
    QString renderInlineInternal(const QString &text, bool allowLinks, int depth);

    bool tryParseCodeSpan(const QString &text, int pos, QString *html, int *consumed);
    bool tryParseImageOrLink(const QString &text, int pos, bool image,
                             QString *html, int *consumed);
    bool tryParseEmphasis(const QString &text, int pos, QString *html, int *consumed);
    bool tryParseFootnoteRef(const QString &text, int pos, QString *html, int *consumed);

    bool parseLinkTarget(const QString &text, int pos, QString *destination,
                         QString *title, int *width, int *height, int *endPos);
    QString plainTextOf(const QString &markdown) const;
    QString makeAnchor(const QString &text);
    void collectHeadingsFrom(const QVector<Block> &blocks, QList<MarkdownHeading> &out) const;

    bool m_dark = false;
    bool m_autoLineBreak = false;
    bool m_codeHighlight = true;

    QVector<Line> m_lines;
    QHash<QString, LinkRef> m_references;
    QHash<QString, Footnote> m_footnotes;
    QHash<QString, int> m_footnoteIndex;
    QVector<QString> m_footnoteOrder;
    QSet<QString> m_anchors;
};

QVector<Line> Parser::buildLines(const QString &markdown)
{
    QString text = markdown;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    text.replace(QLatin1Char('\t'), QStringLiteral("    "));

    const QStringList raw = text.split(QLatin1Char('\n'));
    QVector<Line> lines;
    lines.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        Line line;
        line.text = raw.at(i);
        line.number = i + 1;
        lines.append(line);
    }
    return lines;
}

void Parser::stripFrontMatter()
{
    if (m_lines.isEmpty()) return;
    if (m_lines.first().text.trimmed() != QLatin1String("---")) return;

    int closing = -1;
    for (int i = 1; i < m_lines.size(); ++i) {
        const QString value = m_lines.at(i).text.trimmed();
        if (value == QLatin1String("---") || value == QLatin1String("...")) {
            closing = i;
            break;
        }
    }
    if (closing < 0) return;
    m_lines.remove(0, closing + 1);
}

void Parser::extractDefinitions()
{
    QVector<Line> kept;
    kept.reserve(m_lines.size());

    bool inFence = false;
    QChar fenceMarker;
    int fenceLength = 0;

    int index = 0;
    while (index < m_lines.size()) {
        const Line &line = m_lines.at(index);

        if (inFence) {
            if (isFenceEnd(line.text, fenceMarker, fenceLength)) inFence = false;
            kept.append(line);
            ++index;
            continue;
        }

        int indent = 0;
        QString info;
        if (parseFenceStart(line.text, &indent, &fenceMarker, &fenceLength, &info)) {
            inFence = true;
            kept.append(line);
            ++index;
            continue;
        }

        const QRegularExpressionMatch footnote = footnotePattern().match(line.text);
        if (footnote.hasMatch()) {
            Footnote note;
            note.id = footnote.captured(1).trimmed();
            note.lines.append(Line{footnote.captured(2), line.number});

            int next = index + 1;
            while (next < m_lines.size()) {
                const QString &candidate = m_lines.at(next).text;
                if (isBlank(candidate)) {
                    int after = next + 1;
                    while (after < m_lines.size() && isBlank(m_lines.at(after).text)) ++after;
                    if (after < m_lines.size() && leadingSpaces(m_lines.at(after).text) >= 2) {
                        note.lines.append(Line{QString(), 0});
                        ++next;
                        continue;
                    }
                    break;
                }
                if (leadingSpaces(candidate) < 2) break;

                note.lines.append(Line{stripIndent(candidate, qMin(leadingSpaces(candidate), 4)),
                                       m_lines.at(next).number});
                ++next;
            }

            if (!note.id.isEmpty()) {
                m_footnotes.insert(normalizeReferenceId(note.id), note);
            }
            index = next;
            continue;
        }

        const QRegularExpressionMatch reference = referencePattern().match(line.text);
        if (reference.hasMatch()) {
            LinkRef ref;
            ref.destination = reference.captured(2).trimmed();
            if (ref.destination.startsWith(QLatin1Char('<'))) {
                ref.destination = ref.destination.mid(1, ref.destination.size() - 2);
            }
            ref.title = reference.captured(3);
            m_references.insert(normalizeReferenceId(reference.captured(1)), ref);
            ++index;
            continue;
        }

        kept.append(line);
        ++index;
    }

    m_lines = kept;
}

Block Parser::makeHeading(int level, const QString &text, int lineNumber)
{
    Block heading;
    heading.type = Block::Heading;
    heading.level = qBound(1, level, 6);
    heading.text = text;
    heading.line = lineNumber;
    heading.anchor = makeAnchor(plainTextOf(text));
    return heading;
}

QVector<Block> Parser::parseBlocks(const QVector<Line> &lines, int begin, int end)
{
    QVector<Block> blocks;
    int index = begin;

    while (index < end) {
        const QString &line = lines.at(index).text;

        if (isBlank(line)) {
            ++index;
            continue;
        }

        // 围栏代码块
        int fenceIndent = 0;
        QChar fenceMarker;
        int fenceLength = 0;
        QString fenceInfo;
        if (parseFenceStart(line, &fenceIndent, &fenceMarker, &fenceLength, &fenceInfo)) {
            Block code;
            code.type = Block::CodeBlock;
            code.info = fenceInfo;
            code.line = lines.at(index).number;

            int next = index + 1;
            while (next < end) {
                if (isFenceEnd(lines.at(next).text, fenceMarker, fenceLength)) {
                    ++next;
                    break;
                }
                code.code.append(stripIndent(lines.at(next).text, fenceIndent));
                ++next;
            }
            blocks.append(code);
            index = next;
            continue;
        }

        // ATX 标题
        const QRegularExpressionMatch atx = atxHeadingPattern().match(line);
        if (atx.hasMatch()) {
            const QString text = trimTrailingHashes(atx.captured(2));
            blocks.append(makeHeading(atx.captured(1).size(), text, lines.at(index).number));
            ++index;
            continue;
        }

        // Setext 标题
        if (index + 1 < end) {
            const QRegularExpressionMatch underline = setextPattern().match(lines.at(index + 1).text);
            if (underline.hasMatch() && !isBlockStart(line)) {
                const int spaces = leadingSpaces(line);
                const QString text = stripIndent(line, qMin(spaces, 3)).trimmed();
                const int level = underline.captured(1).startsWith(QLatin1Char('=')) ? 1 : 2;
                blocks.append(makeHeading(level, text, lines.at(index).number));
                index += 2;
                continue;
            }
        }

        // 分隔线
        if (thematicBreakPattern().match(line).hasMatch()) {
            Block hr;
            hr.type = Block::ThematicBreak;
            blocks.append(hr);
            ++index;
            continue;
        }

        // 引用
        const int quoteSpaces = leadingSpaces(line);
        if (quoteSpaces <= 3 && line.mid(quoteSpaces).startsWith(QLatin1Char('>'))) {
            QVector<Line> inner;
            int next = index;
            while (next < end) {
                const QString &candidate = lines.at(next).text;
                const int spaces = leadingSpaces(candidate);
                if (spaces <= 3 && candidate.mid(spaces).startsWith(QLatin1Char('>'))) {
                    QString content = candidate.mid(spaces + 1);
                    if (content.startsWith(QLatin1Char(' '))) content.remove(0, 1);
                    inner.append(Line{content, lines.at(next).number});
                    ++next;
                    continue;
                }
                if (!isBlank(candidate) && !inner.isEmpty() && !isBlockStart(candidate)) {
                    inner.append(Line{candidate, lines.at(next).number});
                    ++next;
                    continue;
                }
                break;
            }

            Block quote;
            quote.type = Block::BlockQuote;
            quote.children = parseBlocks(inner, 0, inner.size());
            blocks.append(quote);
            index = next;
            continue;
        }

        // 列表
        if (listPattern().match(line).hasMatch()) {
            int next = index;
            blocks.append(parseList(lines, index, end, &next));
            index = next;
            continue;
        }

        // 缩进代码块
        if (leadingSpaces(line) >= 4) {
            Block code;
            code.type = Block::CodeBlock;
            int next = index;
            while (next < end) {
                const QString &candidate = lines.at(next).text;
                if (isBlank(candidate)) {
                    code.code.append(QString());
                    ++next;
                    continue;
                }
                if (leadingSpaces(candidate) < 4) break;
                code.code.append(stripIndent(candidate, 4));
                ++next;
            }
            while (!code.code.isEmpty() && code.code.last().isEmpty()) code.code.removeLast();
            blocks.append(code);
            index = next;
            continue;
        }

        // 表格
        if (line.contains(QLatin1Char('|')) && index + 1 < end
            && parseTableDelimiter(lines.at(index + 1).text, nullptr)) {
            int next = index;
            blocks.append(parseTable(lines, index, end, &next));
            index = next;
            continue;
        }

        // 段落
        QStringList parts;
        int next = index;
        while (next < end) {
            const QString &candidate = lines.at(next).text;
            if (isBlank(candidate)) break;
            if (next > index) {
                if (isBlockStart(candidate)) break;
                if (next + 1 < end
                    && parseTableDelimiter(lines.at(next + 1).text, nullptr)
                    && candidate.contains(QLatin1Char('|'))) {
                    break;
                }
            }
            parts.append(stripIndent(candidate, qMin(leadingSpaces(candidate), 3)));
            ++next;
        }

        if (!parts.isEmpty()) {
            Block paragraph;
            paragraph.type = Block::Paragraph;
            paragraph.text = parts.join(QLatin1Char('\n'));
            paragraph.line = lines.at(index).number;
            blocks.append(paragraph);
        }
        index = next;
    }

    return blocks;
}

Block Parser::parseList(const QVector<Line> &lines, int begin, int end, int *next)
{
    Block list;
    list.type = Block::List;

    const QRegularExpressionMatch first = listPattern().match(lines.at(begin).text);
    const QString firstMarker = first.captured(2);
    list.ordered = firstMarker.at(0).isDigit();
    list.start = list.ordered
        ? firstMarker.left(firstMarker.size() - 1).toInt()
        : 1;
    const QChar bullet = list.ordered ? firstMarker.at(firstMarker.size() - 1) : firstMarker.at(0);
    const int baseIndent = first.captured(1).size();

    int index = begin;
    while (index < end) {
        const QRegularExpressionMatch marker = listPattern().match(lines.at(index).text);
        if (!marker.hasMatch()) break;

        const QString value = marker.captured(2);
        const bool ordered = value.at(0).isDigit();
        const QChar currentBullet = ordered ? value.at(value.size() - 1) : value.at(0);
        if (ordered != list.ordered) break;
        if (!list.ordered && currentBullet != bullet) break;
        if (marker.captured(1).size() != baseIndent) break;

        const int spacesAfter = marker.captured(3).size();
        const int contentIndent = baseIndent + value.size() + qMin(spacesAfter, 4);

        Block item;
        item.type = Block::ListItem;
        item.line = lines.at(index).number;

        QVector<Line> itemLines;
        itemLines.append(Line{marker.captured(4), lines.at(index).number});

        bool itemLoose = false;
        int cursor = index + 1;
        while (cursor < end) {
            const QString &candidate = lines.at(cursor).text;

            if (isBlank(candidate)) {
                int after = cursor + 1;
                while (after < end && isBlank(lines.at(after).text)) ++after;
                if (after >= end) {
                    cursor = after;
                    break;
                }

                const QRegularExpressionMatch sibling = listPattern().match(lines.at(after).text);
                if (sibling.hasMatch()
                    && sibling.captured(1).size() == baseIndent
                    && sibling.captured(2).at(0).isDigit() == ordered) {
                    list.loose = true;
                    itemLoose = true;
                    cursor = after;
                    break;
                }

                if (leadingSpaces(lines.at(after).text) >= contentIndent) {
                    itemLines.append(Line{QString(), 0});
                    itemLoose = true;
                    cursor = after;
                    continue;
                }
                cursor = after;
                break;
            }

            const QRegularExpressionMatch sibling = listPattern().match(candidate);
            if (sibling.hasMatch()
                && sibling.captured(1).size() == baseIndent
                && sibling.captured(2).at(0).isDigit() == ordered) {
                break;
            }

            const int spaces = leadingSpaces(candidate);
            if (spaces >= contentIndent) {
                itemLines.append(Line{stripIndent(candidate, contentIndent),
                                      lines.at(cursor).number});
                ++cursor;
                continue;
            }

            break;
        }

        // 任务列表
        for (int i = 0; i < itemLines.size(); ++i) {
            if (isBlank(itemLines.at(i).text)) continue;
            static const QRegularExpression taskPattern(
                QStringLiteral("^\\[([ xX])\\][ ]+(.*)$"));
            const QRegularExpressionMatch task = taskPattern.match(itemLines.at(i).text);
            if (task.hasMatch()) {
                item.task = true;
                item.checked = task.captured(1).compare(QStringLiteral("x"), Qt::CaseInsensitive) == 0;
                itemLines[i].text = task.captured(2);
            }
            break;
        }

        item.children = parseBlocks(itemLines, 0, itemLines.size());
        if (itemLoose) list.loose = true;
        list.items.append(item);
        index = cursor;

        if (index >= end) break;
    }

    if (next) *next = index;
    return list;
}

Block Parser::parseTable(const QVector<Line> &lines, int begin, int end, int *next)
{
    Block table;
    table.type = Block::Table;

    parseTableDelimiter(lines.at(begin + 1).text, &table.aligns);
    table.header = splitTableRow(lines.at(begin).text);

    int index = begin + 2;
    while (index < end) {
        const QString &line = lines.at(index).text;
        if (isBlank(line) || !line.contains(QLatin1Char('|'))) break;
        if (thematicBreakPattern().match(line).hasMatch()) break;
        table.rows.append(splitTableRow(line));
        ++index;
    }

    while (table.header.size() < table.aligns.size()) table.header.append(QString());
    if (table.header.size() > table.aligns.size()) {
        while (table.aligns.size() < table.header.size()) table.aligns.append(0);
    }

    for (QStringList &row : table.rows) {
        while (row.size() < table.header.size()) row.append(QString());
        while (row.size() > table.header.size()) row.removeLast();
    }

    if (next) *next = index;
    return table;
}

QString Parser::render()
{
    QVector<Block> blocks = parseBlocks(m_lines, 0, m_lines.size());
    QString html = renderBlocks(blocks);
    html += renderFootnotes();
    return html;
}

QList<MarkdownHeading> Parser::collectHeadings()
{
    QList<MarkdownHeading> headings;
    const QVector<Block> blocks = parseBlocks(m_lines, 0, m_lines.size());
    collectHeadingsFrom(blocks, headings);
    return headings;
}

void Parser::collectHeadingsFrom(const QVector<Block> &blocks,
                                 QList<MarkdownHeading> &out) const
{
    for (const Block &block : blocks) {
        if (block.type == Block::Heading) {
            MarkdownHeading heading;
            heading.level = block.level;
            heading.text = plainTextOf(block.text);
            heading.line = block.line;
            heading.anchor = block.anchor;
            out.append(heading);
        }
        collectHeadingsFrom(block.children, out);
        for (const Block &item : block.items) {
            collectHeadingsFrom(item.children, out);
        }
    }
}

QString Parser::renderBlocks(const QVector<Block> &blocks, bool tight)
{
    QString html;
    for (const Block &block : blocks) {
        if (tight && block.type == Block::Paragraph) {
            html += renderInline(block.text);
            html += QLatin1Char('\n');
        } else {
            html += renderBlock(block);
        }
    }
    return html;
}

QString Parser::renderBlock(const Block &block)
{
    switch (block.type) {
    case Block::Heading: {
        const QString tag = QStringLiteral("h%1").arg(block.level);
        return QStringLiteral("<%1 style=\"font-weight:bold;\"><a name=\"%2\"></a>%3</%1>\n")
            .arg(tag, escapeHtml(block.anchor), renderInline(block.text));
    }
    case Block::Paragraph: {
        const QString content = renderInline(block.text);
        if (content.trimmed().isEmpty()) return QString();
        return QStringLiteral("<p>%1</p>\n").arg(content);
    }
    case Block::CodeBlock: {
        QString language;
        if (!block.info.isEmpty()) {
            language = block.info.split(QRegularExpression(QStringLiteral("\\s+"))).first();
        }
        const QString body = m_codeHighlight
            ? highlightCode(block.code.join(QLatin1Char('\n')), language, m_dark)
            : escapeHtml(block.code.join(QLatin1Char('\n')));

        // 行号列：与 VNote 一致，左侧独立灰色栏
        QString gutter;
        for (int i = 0; i < block.code.size(); ++i) {
            if (i > 0) gutter += QLatin1Char('\n');
            gutter += QString::number(i + 1);
        }

        const QString gutterBg = m_dark ? QStringLiteral("#333333") : QStringLiteral("#ececec");
        const QString codeBg = m_dark ? QStringLiteral("#2b2b2b") : QStringLiteral("#f5f5f5");
        const QString gutterColor = m_dark ? QStringLiteral("#8b949e") : QStringLiteral("#a0a4a8");
        const QString textColor = m_dark ? QStringLiteral("#d4d4d4") : QStringLiteral("#24292e");
        const QString lineColor = m_dark ? QStringLiteral("#3c3c3c") : QStringLiteral("#e3e3e3");

        QString html;
        html += QStringLiteral(
            "<table class=\"code-block\" width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" "
            "style=\"margin:6px 0 14px 0;\">\n<tr>\n");
        html += QStringLiteral("<td width=\"44\" align=\"right\" bgcolor=\"%1\" "
                               "style=\"padding:8px 8px 8px 6px; border-right:1px solid %2;\">"
                               "<pre style=\"margin:0; color:%3;\">%4</pre></td>\n")
            .arg(gutterBg, lineColor, gutterColor, escapeHtml(gutter));
        html += QStringLiteral("<td bgcolor=\"%1\" style=\"padding:8px 12px;\">"
                               "<pre style=\"margin:0; color:%2;\">%3</pre></td>\n")
            .arg(codeBg, textColor, body);
        html += QStringLiteral("</tr>\n</table>\n");
        return html;
    }
    case Block::BlockQuote: {
        return QStringLiteral("<blockquote>\n%1</blockquote>\n")
            .arg(renderBlocks(block.children));
    }
    case Block::List:
        return renderList(block);
    case Block::ListItem:
        return renderBlocks(block.children, true);
    case Block::Table:
        return renderTable(block);
    case Block::ThematicBreak:
        return QStringLiteral("<hr/>\n");
    }

    return QString();
}

QString Parser::renderList(const Block &block)
{
    const QString tag = block.ordered ? QStringLiteral("ol") : QStringLiteral("ul");
    QString html = QStringLiteral("<%1").arg(tag);
    if (block.ordered && block.start != 1) {
        html += QStringLiteral(" start=\"%1\"").arg(block.start);
    }
    html += QStringLiteral(">\n");

    for (const Block &item : block.items) {
        html += QStringLiteral("<li>");
        if (item.task) {
            html += QStringLiteral("<span class=\"task\">%1</span> ")
                .arg(item.checked ? QStringLiteral("☑") : QStringLiteral("☐"));
        }
        html += renderBlocks(item.children, !block.loose);
        html += QStringLiteral("</li>\n");
    }

    html += QStringLiteral("</%1>\n").arg(tag);
    return html;
}

QString Parser::renderTable(const Block &block)
{
    const QString rowColor = m_dark ? QStringLiteral("#232323") : QStringLiteral("#fafbfc");
    const QString borderColor = m_dark ? QStringLiteral("#3c3c3c") : QStringLiteral("#dfe2e6");
    const QString headColor = m_dark ? QStringLiteral("#2b2b2b") : QStringLiteral("#f2f3f5");
    const QString cellStyle = QStringLiteral("border:1px solid %1; padding:5px 9px; vertical-align:top;")
                                  .arg(borderColor);
    const QString headStyle = cellStyle + QStringLiteral(" background-color:%1; text-align:left;")
                                               .arg(headColor);

    auto alignAttribute = [](int align) -> QString {
        if (align == 1) return QStringLiteral(" align=\"center\"");
        if (align == 2) return QStringLiteral(" align=\"right\"");
        return QString();
    };

    QString html = QStringLiteral(
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"border-collapse:collapse;\">\n<thead><tr>\n");

    for (int i = 0; i < block.header.size(); ++i) {
        const int align = i < block.aligns.size() ? block.aligns.at(i) : 0;
        html += QStringLiteral("<th%1 bgcolor=\"%2\" style=\"%3\">%4</th>\n")
            .arg(alignAttribute(align), headColor, headStyle, renderInline(block.header.at(i)));
    }
    html += QStringLiteral("</tr></thead>\n<tbody>\n");

    for (int rowIndex = 0; rowIndex < block.rows.size(); ++rowIndex) {
        const QStringList &row = block.rows.at(rowIndex);
        const bool striped = (rowIndex % 2) == 1;
        html += QStringLiteral("<tr>\n");
        for (int i = 0; i < row.size(); ++i) {
            const int align = i < block.aligns.size() ? block.aligns.at(i) : 0;
            QString attributes = alignAttribute(align);
            attributes += QStringLiteral(" style=\"%1\"").arg(cellStyle);
            if (striped) attributes += QStringLiteral(" bgcolor=\"%1\"").arg(rowColor);
            html += QStringLiteral("<td%1>%2</td>\n")
                .arg(attributes, renderInline(row.at(i)));
        }
        html += QStringLiteral("</tr>\n");
    }

    html += QStringLiteral("</tbody></table>\n");
    return html;
}

QString Parser::renderFootnotes()
{
    if (m_footnoteOrder.isEmpty()) return QString();

    QString html = QStringLiteral("<hr/>\n<div class=\"footnotes\">\n");
    for (int i = 0; i < m_footnoteOrder.size(); ++i) {
        const QString id = m_footnoteOrder.at(i);
        const Footnote note = m_footnotes.value(id);
        const QVector<Block> blocks = parseBlocks(note.lines, 0, note.lines.size());
        html += QStringLiteral("<p class=\"footnote\"><a name=\"fn-%1\"></a><sup>%1.</sup> %2</p>\n")
            .arg(QString::number(i + 1), renderBlocks(blocks, true));
    }
    html += QStringLiteral("</div>\n");
    return html;
}

QString Parser::plainTextOf(const QString &markdown) const
{
    return MarkdownUtils::stripInlineMarkdown(markdown).trimmed();
}

QString Parser::makeAnchor(const QString &text)
{
    QString base;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch.isLetterOrNumber()) {
            base += ch.toLower();
        } else if (ch == QLatin1Char(' ') || ch == QLatin1Char('-') || ch == QLatin1Char('_')) {
            base += QLatin1Char('-');
        }
    }
    while (base.contains(QStringLiteral("--"))) {
        base.replace(QStringLiteral("--"), QStringLiteral("-"));
    }
    while (base.startsWith(QLatin1Char('-'))) base.remove(0, 1);
    while (base.endsWith(QLatin1Char('-'))) base.chop(1);
    if (base.isEmpty()) base = QStringLiteral("section");

    QString candidate = base;
    int suffix = 2;
    while (m_anchors.contains(candidate)) {
        candidate = base + QLatin1Char('-') + QString::number(suffix++);
    }
    m_anchors.insert(candidate);
    return candidate;
}

QString Parser::renderInline(const QString &text, bool allowLinks)
{
    return renderInlineInternal(text, allowLinks, 0);
}

QString Parser::renderInlineInternal(const QString &text, bool allowLinks, int depth)
{
    if (depth > 16) return escapeHtml(text);

    const int length = text.size();
    QString html;
    int index = 0;

    while (index < length) {
        const QChar ch = text.at(index);

        // 反斜杠转义
        if (ch == QLatin1Char('\\') && index + 1 < length) {
            const QChar next = text.at(index + 1);
            if (next == QLatin1Char('\n')) {
                html += QStringLiteral("<br/>\n");
                index += 2;
                continue;
            }
            static const QString escapable = QStringLiteral("\\`*_{}[]()#+-.!|~=^<>\"'$");
            if (escapable.contains(next)) {
                html += escapeHtml(QString(next));
                index += 2;
                continue;
            }
        }

        // 行内代码
        QString fragment;
        int consumed = 0;
        if (ch == QLatin1Char('`')
            && tryParseCodeSpan(text, index, &fragment, &consumed)) {
            html += fragment;
            index += consumed;
            continue;
        }

        // 图片与链接
        if (ch == QLatin1Char('!') && index + 1 < length && text.at(index + 1) == QLatin1Char('[')
            && allowLinks && tryParseImageOrLink(text, index, true, &fragment, &consumed)) {
            html += fragment;
            index += consumed;
            continue;
        }
        if (ch == QLatin1Char('[') && allowLinks
            && tryParseFootnoteRef(text, index, &fragment, &consumed)) {
            html += fragment;
            index += consumed;
            continue;
        }
        if (ch == QLatin1Char('[') && allowLinks
            && tryParseImageOrLink(text, index, false, &fragment, &consumed)) {
            html += fragment;
            index += consumed;
            continue;
        }

        // 强调、删除线、高亮、上下标
        if ((ch == QLatin1Char('*') || ch == QLatin1Char('_')
             || ch == QLatin1Char('~') || ch == QLatin1Char('=') || ch == QLatin1Char('^'))
            && tryParseEmphasis(text, index, &fragment, &consumed)) {
            html += fragment;
            index += consumed;
            continue;
        }

        // 自动链接 <http://...> / <mailto:...>
        if (ch == QLatin1Char('<') && allowLinks) {
            static const QRegularExpression angleLink(
                QStringLiteral("^<([a-zA-Z][a-zA-Z0-9+.-]*://[^ <>]+)>"));
            const QRegularExpressionMatch link = angleLink.match(text.mid(index));
            if (link.hasMatch() && isSafeUrl(link.captured(1))) {
                html += QStringLiteral("<a href=\"%1\">%2</a>")
                    .arg(escapeHtml(link.captured(1)), escapeHtml(link.captured(1)));
                index += link.captured(0).size();
                continue;
            }

            static const QRegularExpression mailLink(
                QStringLiteral("^<([A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,})>"));
            const QRegularExpressionMatch mail = mailLink.match(text.mid(index));
            if (mail.hasMatch()) {
                html += QStringLiteral("<a href=\"mailto:%1\">%1</a>")
                    .arg(escapeHtml(mail.captured(1)));
                index += mail.captured(0).size();
                continue;
            }

            // 白名单内联 HTML 标签
            static const QRegularExpression tagPattern(
                QStringLiteral("^<\\s*(/?)\\s*([a-zA-Z][a-zA-Z0-9]*)(?:\\s[^>]*)?>"));
            const QRegularExpressionMatch tag = tagPattern.match(text.mid(index));
            static const QSet<QString> allowedTags = {
                QStringLiteral("b"), QStringLiteral("i"), QStringLiteral("u"),
                QStringLiteral("s"), QStringLiteral("em"), QStringLiteral("strong"),
                QStringLiteral("del"), QStringLiteral("code"), QStringLiteral("kbd"),
                QStringLiteral("mark"), QStringLiteral("sup"), QStringLiteral("sub"),
                QStringLiteral("br"), QStringLiteral("span"), QStringLiteral("small")
            };
            if (tag.hasMatch() && allowedTags.contains(tag.captured(2).toLower())) {
                const QString name = tag.captured(2).toLower();
                if (name == QLatin1String("br")) {
                    html += QStringLiteral("<br/>");
                } else {
                    html += QStringLiteral("<%1%2>")
                        .arg(tag.captured(1), name);
                }
                index += tag.captured(0).size();
                continue;
            }
        }

        // 裸链接
        if (allowLinks && (ch == QLatin1Char('h') || ch == QLatin1Char('H'))
            && (startsWithNoCase(text, index, QStringLiteral("http://"))
                || startsWithNoCase(text, index, QStringLiteral("https://")))
            && (index == 0 || !text.at(index - 1).isLetterOrNumber())) {
            int end = index;
            while (end < length && !text.at(end).isSpace()
                   && text.at(end) != QLatin1Char('<') && text.at(end) != QLatin1Char('>')) {
                ++end;
            }
            QString url = text.mid(index, end - index);
            while (!url.isEmpty()
                   && QStringLiteral(".,;:!?)]}").contains(url.at(url.size() - 1))) {
                url.chop(1);
                --end;
            }
            if (!url.isEmpty() && isSafeUrl(url)) {
                html += QStringLiteral("<a href=\"%1\">%2</a>")
                    .arg(escapeHtml(url), escapeHtml(url));
                index = end;
                continue;
            }
        }

        // HTML 实体
        if (ch == QLatin1Char('&')) {
            static const QRegularExpression entity(
                QStringLiteral("^&(?:#\\d+|#x[0-9a-fA-F]+|[a-zA-Z][a-zA-Z0-9]+);"));
            const QRegularExpressionMatch match = entity.match(text.mid(index));
            if (match.hasMatch()) {
                html += match.captured(0);
                index += match.captured(0).size();
                continue;
            }
            html += QStringLiteral("&amp;");
            ++index;
            continue;
        }

        // 换行与硬换行
        if (ch == QLatin1Char('\n')) {
            html += m_autoLineBreak ? QStringLiteral("<br/>\n") : QStringLiteral(" ");
            ++index;
            continue;
        }
        if (ch == QLatin1Char(' ')) {
            int end = index;
            while (end < length && text.at(end) == QLatin1Char(' ')) ++end;
            if (end < length && text.at(end) == QLatin1Char('\n') && end - index >= 2) {
                html += QStringLiteral("<br/>\n");
                index = end + 1;
                continue;
            }
        }

        html += escapeHtml(QString(ch));
        ++index;
    }

    return html;
}

bool Parser::tryParseCodeSpan(const QString &text, int pos, QString *html, int *consumed)
{
    int run = 0;
    while (pos + run < text.size() && text.at(pos + run) == QLatin1Char('`')) ++run;
    if (run == 0) return false;

    int search = pos + run;
    while (search < text.size()) {
        if (text.at(search) != QLatin1Char('`')) {
            ++search;
            continue;
        }
        int closeRun = 0;
        while (search + closeRun < text.size()
               && text.at(search + closeRun) == QLatin1Char('`')) {
            ++closeRun;
        }
        if (closeRun == run) {
            QString content = text.mid(pos + run, search - pos - run);
            if (content.startsWith(QLatin1Char(' ')) && content.endsWith(QLatin1Char(' '))
                && content.trimmed().size() > 0) {
                content = content.mid(1, content.size() - 2);
            }
            if (html) *html = QStringLiteral("<code>%1</code>").arg(escapeHtml(content));
            if (consumed) *consumed = search + closeRun - pos;
            return true;
        }
        search += closeRun;
    }
    return false;
}

bool Parser::tryParseEmphasis(const QString &text, int pos, QString *html, int *consumed)
{
    const QChar marker = text.at(pos);
    int run = 0;
    while (pos + run < text.size() && text.at(pos + run) == marker) ++run;

    if (marker == QLatin1Char('^') || marker == QLatin1Char('=')) {
        if (run != 1 && marker == QLatin1Char('^')) return false;
        if (marker == QLatin1Char('=') && run != 2) return false;
        const int width = (marker == QLatin1Char('=')) ? 2 : 1;
        const int contentStart = pos + width;
        if (contentStart >= text.size() || text.at(contentStart).isSpace()) return false;

        int search = contentStart;
        while (search + width <= text.size()) {
            if (text.at(search) == QLatin1Char('\\')) {
                search += 2;
                continue;
            }
            if (text.mid(search, width) == QString(marker).repeated(width)) {
                if (search > contentStart && !text.at(search - 1).isSpace()) {
                    const QString inner = text.mid(contentStart, search - contentStart);
                    const QString tag = (marker == QLatin1Char('='))
                        ? QStringLiteral("mark")
                        : QStringLiteral("sup");
                    if (html) {
                        *html = QStringLiteral("<%1>%2</%1>")
                            .arg(tag, renderInlineInternal(inner, true, 1));
                    }
                    if (consumed) *consumed = search + width - pos;
                    return true;
                }
            }
            ++search;
        }
        return false;
    }

    if (marker == QLatin1Char('~')) {
        if (run >= 2) {
            int search = pos + 2;
            while (search + 1 < text.size()) {
                if (text.at(search) == QLatin1Char('\\')) {
                    search += 2;
                    continue;
                }
                if (text.at(search) == QLatin1Char('~') && text.at(search + 1) == QLatin1Char('~')
                    && search > pos + 2 && !text.at(search - 1).isSpace()) {
                    const QString inner = text.mid(pos + 2, search - pos - 2);
                    if (html) {
                        *html = QStringLiteral("<del>%1</del>")
                            .arg(renderInlineInternal(inner, true, 1));
                    }
                    if (consumed) *consumed = search + 2 - pos;
                    return true;
                }
                ++search;
            }
            return false;
        }

        if (pos + 1 >= text.size() || text.at(pos + 1).isSpace()) return false;
        int search = pos + 1;
        while (search < text.size()) {
            if (text.at(search) == QLatin1Char('\\')) {
                search += 2;
                continue;
            }
            if (text.at(search) == QLatin1Char('~') && search > pos + 1
                && !text.at(search - 1).isSpace()) {
                const QString inner = text.mid(pos + 1, search - pos - 1);
                if (html) {
                    *html = QStringLiteral("<sub>%1</sub>")
                        .arg(renderInlineInternal(inner, true, 1));
                }
                if (consumed) *consumed = search + 1 - pos;
                return true;
            }
            ++search;
        }
        return false;
    }

    // * 与 _
    if (run == 0) return false;
    if (pos + run >= text.size() || text.at(pos + run).isSpace()) return false;
    if (marker == QLatin1Char('_') && pos > 0 && text.at(pos - 1).isLetterOrNumber()) {
        return false;
    }

    auto canClose = [&text, marker](int index, int width) -> bool {
        if (index <= 0 || text.at(index - 1).isSpace()) return false;
        if (marker == QLatin1Char('_') && index + width < text.size()
            && text.at(index + width).isLetterOrNumber()) {
            return false;
        }
        return true;
    };

    auto findClose = [&text, marker, &canClose](int from, int width) -> int {
        int search = from;
        while (search + width <= text.size()) {
            if (text.at(search) == QLatin1Char('\\')) {
                search += 2;
                continue;
            }
            if (text.at(search) == QLatin1Char('`')) {
                int ticks = 0;
                while (search + ticks < text.size()
                       && text.at(search + ticks) == QLatin1Char('`')) {
                    ++ticks;
                }
                int close = text.indexOf(QString(QLatin1Char('`')).repeated(ticks),
                                         search + ticks);
                search = (close < 0) ? text.size() : close + ticks;
                continue;
            }
            if (text.at(search) == marker) {
                int closeRun = 0;
                while (search + closeRun < text.size()
                       && text.at(search + closeRun) == marker) {
                    ++closeRun;
                }
                if (closeRun >= width && canClose(search, width)) {
                    return search;
                }
                search += closeRun;
                continue;
            }
            ++search;
        }
        return -1;
    };

    if (run >= 2) {
        const int close = findClose(pos + 2, 2);
        if (close > 0) {
            const QString inner = text.mid(pos + 2, close - pos - 2);
            if (html) {
                *html = QStringLiteral("<strong>%1</strong>")
                    .arg(renderInlineInternal(inner, true, 1));
            }
            if (consumed) *consumed = close + 2 - pos;
            return true;
        }
    }

    const int close = findClose(pos + 1, 1);
    if (close > 0) {
        const QString inner = text.mid(pos + 1, close - pos - 1);
        if (html) {
            *html = QStringLiteral("<em>%1</em>")
                .arg(renderInlineInternal(inner, true, 1));
        }
        if (consumed) *consumed = close + 1 - pos;
        return true;
    }

    return false;
}

bool Parser::tryParseFootnoteRef(const QString &text, int pos, QString *html, int *consumed)
{
    if (pos + 2 >= text.size() || text.at(pos + 1) != QLatin1Char('^')) return false;

    const int close = text.indexOf(QLatin1Char(']'), pos + 2);
    if (close < 0) return false;

    const QString id = normalizeReferenceId(text.mid(pos + 2, close - pos - 2));
    if (!m_footnotes.contains(id)) return false;

    int number = m_footnoteIndex.value(id, 0);
    if (number == 0) {
        m_footnoteOrder.append(id);
        number = m_footnoteOrder.size();
        m_footnoteIndex.insert(id, number);
    }

    if (html) {
        *html = QStringLiteral(
            "<sup><a href=\"#fn-%1\" name=\"fnref-%1\">[%1]</a></sup>")
            .arg(QString::number(number));
    }
    if (consumed) *consumed = close + 1 - pos;
    return true;
}

bool Parser::tryParseImageOrLink(const QString &text, int pos, bool image,
                                 QString *html, int *consumed)
{
    int bracket = pos;
    if (image) {
        if (pos + 1 >= text.size() || text.at(pos + 1) != QLatin1Char('[')) return false;
        bracket = pos + 1;
    }
    if (text.at(bracket) != QLatin1Char('[')) return false;

    int depth = 0;
    int labelEnd = -1;
    for (int i = bracket; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch == QLatin1Char('\\')) {
            ++i;
            continue;
        }
        if (ch == QLatin1Char('[')) {
            ++depth;
        } else if (ch == QLatin1Char(']')) {
            --depth;
            if (depth == 0) {
                labelEnd = i;
                break;
            }
        }
    }
    if (labelEnd < 0) return false;

    const QString label = text.mid(bracket + 1, labelEnd - bracket - 1);
    QString destination;
    QString title;
    int width = 0;
    int height = 0;
    int endPos = labelEnd + 1;

    if (endPos < text.size() && text.at(endPos) == QLatin1Char('(')) {
        if (!parseLinkTarget(text, endPos, &destination, &title, &width, &height, &endPos)) {
            return false;
        }
    } else if (endPos < text.size() && text.at(endPos) == QLatin1Char('[')) {
        const int referenceEnd = text.indexOf(QLatin1Char(']'), endPos + 1);
        if (referenceEnd < 0) return false;
        QString id = text.mid(endPos + 1, referenceEnd - endPos - 1);
        if (id.isEmpty()) id = label;
        const LinkRef ref = m_references.value(normalizeReferenceId(id));
        if (ref.destination.isEmpty()) return false;
        destination = ref.destination;
        title = ref.title;
        endPos = referenceEnd + 1;
    } else {
        const LinkRef ref = m_references.value(normalizeReferenceId(label));
        if (ref.destination.isEmpty()) return false;
        destination = ref.destination;
        title = ref.title;
    }

    if (!isSafeUrl(destination)) return false;

    if (image) {
        QString imageTag = QStringLiteral("<img src=\"%1\" alt=\"%2\"")
            .arg(escapeHtml(destination), escapeHtml(plainTextOf(label)));
        if (!title.isEmpty()) {
            imageTag += QStringLiteral(" title=\"%1\"").arg(escapeHtml(title));
        }
        if (width > 0) imageTag += QStringLiteral(" width=\"%1\"").arg(width);
        if (height > 0) imageTag += QStringLiteral(" height=\"%1\"").arg(height);
        imageTag += QStringLiteral("/>");
        if (html) *html = imageTag;
    } else {
        QString link = QStringLiteral("<a href=\"%1\"").arg(escapeHtml(destination));
        if (!title.isEmpty()) {
            link += QStringLiteral(" title=\"%1\"").arg(escapeHtml(title));
        }
        link += QStringLiteral(">%1</a>")
            .arg(renderInlineInternal(label, true, 1));
        if (html) *html = link;
    }

    if (consumed) *consumed = endPos - pos;
    return true;
}

bool Parser::parseLinkTarget(const QString &text, int pos, QString *destination,
                             QString *title, int *width, int *height, int *endPos)
{
    if (pos >= text.size() || text.at(pos) != QLatin1Char('(')) return false;

    int index = pos + 1;
    while (index < text.size() && text.at(index).isSpace()) ++index;

    QString dest;
    if (index < text.size() && text.at(index) == QLatin1Char('<')) {
        const int close = text.indexOf(QLatin1Char('>'), index + 1);
        if (close < 0) return false;
        dest = text.mid(index + 1, close - index - 1);
        index = close + 1;
    } else {
        int depth = 0;
        while (index < text.size()) {
            const QChar ch = text.at(index);
            if (ch == QLatin1Char('\\') && index + 1 < text.size()) {
                dest += text.at(index + 1);
                index += 2;
                continue;
            }
            if (ch == QLatin1Char('(')) {
                ++depth;
            } else if (ch == QLatin1Char(')')) {
                if (depth == 0) break;
                --depth;
            } else if (ch.isSpace()) {
                break;
            }
            dest += ch;
            ++index;
        }
    }

    int localWidth = 0;
    int localHeight = 0;
    while (index < text.size() && text.at(index).isSpace()) ++index;

    if (index < text.size() && text.at(index) == QLatin1Char('=')) {
        ++index;
        int value = 0;
        bool hasValue = false;
        while (index < text.size() && text.at(index).isDigit()) {
            value = value * 10 + (text.at(index).unicode() - '0');
            hasValue = true;
            ++index;
        }
        if (hasValue) localWidth = value;
        if (index < text.size() && (text.at(index) == QLatin1Char('x')
                                    || text.at(index) == QLatin1Char('X'))) {
            ++index;
            int h = 0;
            bool hasHeight = false;
            while (index < text.size() && text.at(index).isDigit()) {
                h = h * 10 + (text.at(index).unicode() - '0');
                hasHeight = true;
                ++index;
            }
            if (hasHeight) localHeight = h;
        }
        while (index < text.size() && text.at(index).isSpace()) ++index;
    }

    QString localTitle;
    if (index < text.size() && (text.at(index) == QLatin1Char('"')
                                || text.at(index) == QLatin1Char('\'')
                                || text.at(index) == QLatin1Char('('))) {
        const QChar open = text.at(index);
        const QChar close = (open == QLatin1Char('(')) ? QLatin1Char(')') : open;
        ++index;
        while (index < text.size()) {
            const QChar ch = text.at(index);
            if (ch == QLatin1Char('\\') && index + 1 < text.size()) {
                localTitle += text.at(index + 1);
                index += 2;
                continue;
            }
            if (ch == close) {
                ++index;
                break;
            }
            localTitle += ch;
            ++index;
        }
        while (index < text.size() && text.at(index).isSpace()) ++index;
    }

    if (index >= text.size() || text.at(index) != QLatin1Char(')')) return false;

    if (destination) *destination = dest;
    if (title) *title = localTitle;
    if (width) *width = localWidth;
    if (height) *height = localHeight;
    if (endPos) *endPos = index + 1;
    return true;
}

bool isSafeUrl(const QString &url)
{
    const QString value = url.trimmed().toLower();
    if (value.startsWith(QStringLiteral("javascript:"))) return false;
    if (value.startsWith(QStringLiteral("vbscript:"))) return false;
    if (value.startsWith(QStringLiteral("data:"))
        && !value.startsWith(QStringLiteral("data:image/"))) {
        return false;
    }
    return true;
}

QString styleTemplate()
{
    return QStringLiteral(R"CSS(
body {
    color: @text;
    background-color: @bg;
}
p {
    margin: 0 0 10px 0;
}
h1, h2, h3, h4, h5, h6 {
    color: @heading;
    font-weight: bold;
    margin: 18px 0 8px 0;
}
h1 { font-size: 19pt; }
h2 { font-size: 15pt; }
h3 { font-size: 13pt; }
h4 { font-size: 11.5pt; }
h5 { font-size: 10.5pt; }
h6 { font-size: 10.5pt; color: @muted; }
a {
    color: @link;
    text-decoration: underline;
}
ul, ol {
    margin: 4px 0 10px 0;
}
li {
    margin: 2px 0;
}
code {
    font-family: "Consolas", "Courier New", monospace;
    background-color: @codeBg;
    color: @codeText;
    font-size: 9.5pt;
}
pre {
    font-family: "Consolas", "Courier New", monospace;
    font-size: 9.5pt;
    margin: 0;
}
blockquote {
    margin: 10px 0 14px 0;
    padding: 10px 14px;
    background-color: @quoteBg;
    color: @quoteText;
}
table {
    border-collapse: collapse;
    margin: 6px 0 12px 0;
}
hr {
    border: 0;
    border-top: 1px solid @border;
}
mark {
    background-color: @markBg;
    color: @text;
}
del {
    color: @muted;
}
.task {
    color: @accent;
}
.footnotes {
    color: @muted;
    font-size: 13px;
}
.footnote {
    margin: 4px 0;
}
img {
    margin: 4px 0;
}
)CSS");
}

// 主题颜色替换：@变量 -> 具体颜色
QString applyThemeColors(QString css, bool dark)
{
    struct Colors
    {
        const char *text;
        const char *bg;
        const char *heading;
        const char *link;
        const char *border;
        const char *codeBg;
        const char *codeText;
        const char *codeHeaderBg;
        const char *quoteBg;
        const char *quoteText;
        const char *quoteBorder;
        const char *thBg;
        const char *markBg;
        const char *muted;
        const char *accent;
    };

    const Colors light = {
        "#24292e", "#ffffff", "#1f2328", "#0969da",
        "#d0d7de", "#f6f8fa", "#24292e", "#eaeef2",
        "#f6f8fa", "#57606a", "#d0d7de", "#f6f8fa",
        "#fff8c5", "#6e7781", "#1a7f37"
    };
    const Colors darkColors = {
        "#d4d4d4", "#1e1e1e", "#e6edf3", "#6cb6ff",
        "#3c3c3c", "#2b2b2b", "#d4d4d4", "#333333",
        "#252526", "#a8b1bb", "#3c3c3c", "#2b2b2b",
        "#5c4b00", "#8b949e", "#3fb950"
    };
    const Colors &colors = dark ? darkColors : light;

    css.replace(QStringLiteral("@text"), QString::fromLatin1(colors.text));
    css.replace(QStringLiteral("@bg"), QString::fromLatin1(colors.bg));
    css.replace(QStringLiteral("@heading"), QString::fromLatin1(colors.heading));
    css.replace(QStringLiteral("@link"), QString::fromLatin1(colors.link));
    css.replace(QStringLiteral("@border"), QString::fromLatin1(colors.border));
    css.replace(QStringLiteral("@codeBg"), QString::fromLatin1(colors.codeBg));
    css.replace(QStringLiteral("@codeText"), QString::fromLatin1(colors.codeText));
    css.replace(QStringLiteral("@codeHeaderBg"), QString::fromLatin1(colors.codeHeaderBg));
    css.replace(QStringLiteral("@quoteBg"), QString::fromLatin1(colors.quoteBg));
    css.replace(QStringLiteral("@quoteText"), QString::fromLatin1(colors.quoteText));
    css.replace(QStringLiteral("@quoteBorder"), QString::fromLatin1(colors.quoteBorder));
    css.replace(QStringLiteral("@thBg"), QString::fromLatin1(colors.thBg));
    css.replace(QStringLiteral("@markBg"), QString::fromLatin1(colors.markBg));
    css.replace(QStringLiteral("@muted"), QString::fromLatin1(colors.muted));
    css.replace(QStringLiteral("@accent"), QString::fromLatin1(colors.accent));
    return css;
}

// 浏览器（QWebEngineView）完整 CSS，作为 VNote 风格预览的近似实现
QString webStyleTemplate()
{
    return QStringLiteral(R"CSS(
html {
    background-color: @bg;
}
body {
    color: @text;
    background-color: @bg;
    font-family: -apple-system, "Segoe UI", "PingFang SC", "Microsoft YaHei", sans-serif;
    font-size: 16px;
    line-height: 1.65;
    margin: 0 auto;
    padding: 28px 36px 56px 36px;
    max-width: 900px;
    word-wrap: break-word;
}
p {
    margin: 0 0 12px 0;
}
h1, h2, h3, h4, h5, h6 {
    color: @heading;
    font-weight: 700;
    line-height: 1.35;
    margin: 22px 0 10px 0;
}
h1 { font-size: 1.75em; }
h2 { font-size: 1.45em; }
h3 { font-size: 1.22em; }
h4 { font-size: 1.08em; }
h5, h6 { font-size: 1em; color: @muted; }
a {
    color: @link;
    text-decoration: underline;
}
ul, ol {
    margin: 6px 0 12px 0;
    padding-left: 26px;
}
li {
    margin: 3px 0;
}
code {
    font-family: Consolas, "Courier New", monospace;
    background-color: @codeBg;
    font-size: 0.92em;
    padding: 1px 4px;
    border-radius: 3px;
}
pre {
    font-family: Consolas, "Courier New", monospace;
    font-size: 0.9em;
    line-height: 1.55;
    margin: 0;
    background: transparent;
}
pre code {
    background: transparent;
    padding: 0;
}
blockquote {
    margin: 12px 0 16px 0;
    padding: 12px 16px;
    background-color: @quoteBg;
    color: @quoteText;
    border-left: 4px solid @quoteBorder;
    border-radius: 4px;
}
table {
    border-collapse: collapse;
    margin: 8px 0 16px 0;
    width: 100%;
}
th, td {
    border: 1px solid @border;
    padding: 6px 12px;
    vertical-align: top;
}
th {
    background-color: @thBg;
    color: @heading;
    font-weight: 600;
    text-align: left;
}
table.code-block {
    width: auto;
    margin: 10px 0 16px 0;
}
table.code-block td {
    border: 0;
}
hr {
    border: 0;
    border-top: 1px solid @border;
    margin: 20px 0;
}
mark {
    background-color: @markBg;
    color: @text;
    padding: 0 2px;
}
del {
    color: @muted;
}
img {
    max-width: 100%;
}
.footnotes {
    color: @muted;
    font-size: 0.9em;
}
)CSS");
}

} // namespace

QString MarkdownRenderer::toHtml(const QString &markdown)
{
    return toHtml(markdown, Options());
}

QString MarkdownRenderer::toHtml(const QString &markdown, const Options &options)
{
    Parser parser(markdown, options);
    return parser.render();
}

QList<MarkdownHeading> MarkdownRenderer::headings(const QString &markdown)
{
    MarkdownRenderer::Options options;
    options.codeHighlight = false;
    Parser parser(markdown, options);
    return parser.collectHeadings();
}

QString MarkdownRenderer::styleSheet(bool dark)
{
    return applyThemeColors(styleTemplate(), dark);
}

QString MarkdownRenderer::webStyleSheet(bool dark)
{
    return applyThemeColors(webStyleTemplate(), dark);
}
