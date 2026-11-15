#include "core/PdfExporter.h"

#include "core/MarkdownRenderer.h"
#include "core/MarkdownUtils.h"

#include <QAbstractTextDocumentLayout>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <QStringList>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>
#include <QVariant>
#include <QVector>

#include <algorithm>

namespace {

QString trText(const char *source)
{
    return QCoreApplication::translate("PdfExporter", source);
}

// 带本地图片加载能力的 QTextDocument：
// 默认实现只读取 Qt 资源，这里把 file:// 图片解码成 QImage 交给富文本引擎。
class ExportDocument : public QTextDocument
{
public:
    ExportDocument() = default;

protected:
    QVariant loadResource(int type, const QUrl &name) override
    {
        if (type == QTextDocument::ImageResource) {
            QUrl resolved = name;
            if (resolved.isRelative()) resolved = baseUrl().resolved(name);
            if (resolved.isLocalFile()) {
                QImage image(resolved.toLocalFile());
                if (!image.isNull()) return image;
            }
        }
        return QTextDocument::loadResource(type, name);
    }
};

struct Section
{
    QString html;    // 已渲染的 HTML
    QString baseDir; // 相对图片的基准目录
};

QUrl localDirectoryUrl(const QString &directory)
{
    if (directory.isEmpty()) return QUrl();

    QUrl url = QUrl::fromLocalFile(QDir::fromNativeSeparators(directory));
    QString path = url.path();
    if (!path.endsWith(QLatin1Char('/'))) {
        path += QLatin1Char('/');
        url.setPath(path);
    }
    return url;
}

void applyLineSpacing(QTextDocument *document)
{
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        QTextBlockFormat format = block.blockFormat();
        format.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
        QTextCursor blockCursor(block);
        blockCursor.setBlockFormat(format);
    }
    cursor.endEditBlock();
}

MarkdownRenderer::Options renderOptions(const PdfExporter::Options &options)
{
    MarkdownRenderer::Options result;
    result.dark = options.dark;
    return result;
}

// 把若干 Section 逐页绘制到同一个 PDF 文件
bool writePdf(const QVector<Section> &sections, const QString &pdfPath,
              const QString &documentTitle, const PdfExporter::Options &options,
              QString *errorMessage)
{
    QSaveFile file(pdfPath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorMessage) *errorMessage = trText("无法写入文件：%1").arg(pdfPath);
        return false;
    }

    QPdfWriter writer(&file);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(18, 18, 18, 18), QPageLayout::Millimeter);
    writer.setResolution(300);
    if (!documentTitle.isEmpty()) writer.setTitle(documentTitle);
    writer.setCreator(QStringLiteral("My_KnowleageBase"));

    QPainter painter;
    if (!painter.begin(&writer)) {
        file.cancelWriting();
        if (errorMessage) *errorMessage = trText("无法创建 PDF：%1").arg(pdfPath);
        return false;
    }

    const QRectF paintRect = writer.pageLayout().paintRectPixels(writer.resolution());
    const QSizeF pageSize(paintRect.width(), paintRect.height());

    bool firstPage = true;
    for (const Section &section : sections) {
        ExportDocument document;
        document.setDefaultStyleSheet(MarkdownRenderer::styleSheet(options.dark));

        // 正文基准字号与预览保持一致（约 16px）
        QFont bodyFont = document.defaultFont();
        if (bodyFont.pointSizeF() > 0.0 && bodyFont.pointSizeF() < 11.0) {
            bodyFont.setPointSizeF(11.0);
            document.setDefaultFont(bodyFont);
        }

        document.setBaseUrl(localDirectoryUrl(section.baseDir));
        document.setHtml(section.html);
        applyLineSpacing(&document);
        document.setPageSize(pageSize);

        const int pages = qMax(1, document.pageCount());
        for (int page = 0; page < pages; ++page) {
            if (!firstPage && !writer.newPage()) break;
            firstPage = false;

            painter.save();
            if (options.dark) painter.fillRect(paintRect, QColor(0x1e, 0x1e, 0x1e));
            painter.translate(paintRect.left(),
                              paintRect.top() - page * pageSize.height());

            QAbstractTextDocumentLayout::PaintContext context;
            context.clip = QRectF(0, page * pageSize.height(),
                                  pageSize.width(), pageSize.height());
            document.documentLayout()->draw(&painter, context);
            painter.restore();
        }
    }

    painter.end();

    if (!file.commit()) {
        if (errorMessage) *errorMessage = trText("保存 PDF 失败：%1").arg(pdfPath);
        return false;
    }
    return true;
}

} // namespace

bool PdfExporter::exportMarkdown(const QString &markdown, const QString &baseDir,
                                 const QString &pdfPath, const Options &options,
                                 QString *errorMessage)
{
    Section section;
    section.html = MarkdownRenderer::toHtml(markdown, renderOptions(options));
    section.baseDir = baseDir;

    QVector<Section> sections;
    sections.append(section);
    return writePdf(sections, pdfPath, QFileInfo(pdfPath).completeBaseName(),
                    options, errorMessage);
}

bool PdfExporter::exportFile(const QString &markdownPath, const QString &pdfPath,
                             const Options &options, QString *errorMessage)
{
    QFile file(markdownPath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorMessage) *errorMessage = trText("无法读取文件：%1").arg(markdownPath);
        return false;
    }
    const QString markdown = QString::fromUtf8(file.readAll());
    file.close();

    return exportMarkdown(markdown, QFileInfo(markdownPath).absolutePath(),
                          pdfPath, options, errorMessage);
}

PdfExporter::Result PdfExporter::exportDirectory(const QString &directoryPath,
                                                const QString &pdfPath,
                                                const Options &options)
{
    Result result;

    const QFileInfo directoryInfo(directoryPath);
    if (!directoryInfo.isDir()) {
        result.error = trText("目录不存在：%1").arg(directoryPath);
        return result;
    }

    QStringList files;
    QDirIterator iterator(directoryPath, QDir::Files | QDir::Readable,
                          QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString path = iterator.next();
        if (MarkdownUtils::isMarkdownFile(path)) files.append(path);
    }
    std::sort(files.begin(), files.end(), [](const QString &left, const QString &right) {
        return left.compare(right, Qt::CaseInsensitive) < 0;
    });

    if (files.isEmpty()) {
        result.error = trText("目录中没有可导出的 Markdown 文件：%1").arg(directoryPath);
        return result;
    }

    const QDir baseDir(directoryPath);
    QVector<Section> sections;

    if (options.tableOfContents) {
        QString toc = QStringLiteral("<h1>%1</h1>")
                          .arg(directoryInfo.fileName().toHtmlEscaped());
        toc += QStringLiteral("<p style=\"color:#8a8f98;\">%1 · %2</p>")
                   .arg(trText("共 %1 篇笔记").arg(files.size()),
                        QDateTime::currentDateTime().toString(
                            QStringLiteral("yyyy-MM-dd HH:mm")));
        toc += QStringLiteral("<h2>%1</h2>").arg(trText("目录"));

        int index = 1;
        for (const QString &path : files) {
            toc += QStringLiteral("<p>%1. %2</p>")
                       .arg(index++)
                       .arg(baseDir.relativeFilePath(path).toHtmlEscaped());
        }

        Section section;
        section.html = toc;
        section.baseDir = directoryPath;
        sections.append(section);
    }

    for (const QString &path : files) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) continue;
        const QString markdown = QString::fromUtf8(file.readAll());
        file.close();

        Section section;
        section.baseDir = QFileInfo(path).absolutePath();
        section.html = QStringLiteral("<h2>%1</h2>")
                           .arg(baseDir.relativeFilePath(path).toHtmlEscaped());
        section.html += MarkdownRenderer::toHtml(markdown, renderOptions(options));
        sections.append(section);
        ++result.fileCount;
    }

    if (result.fileCount == 0) {
        result.error = trText("目录中没有可导出的 Markdown 文件：%1").arg(directoryPath);
        return result;
    }

    result.ok = writePdf(sections, pdfPath, directoryInfo.fileName(),
                         options, &result.error);
    return result;
}
