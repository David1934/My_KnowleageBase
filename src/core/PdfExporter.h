#ifndef PDFEXPORTER_H
#define PDFEXPORTER_H

#include <QString>

// Markdown -> PDF 导出
//
// 使用 QTextDocument + QPdfWriter（QtGui，无需 QtPrintSupport）：
// 每个文件先渲染成富文本，再按 A4 页面尺寸分页绘制到同一个 PDF 设备。
// 目录导出时把全部笔记合并成一个 PDF，并在最前面生成目录页。
class PdfExporter
{
public:
    struct Options
    {
        bool dark = false;          // 深色主题（默认浅色，便于打印与分享）
        bool tableOfContents = true; // 目录导出时是否生成目录页
    };

    struct Result
    {
        bool ok = false;
        int fileCount = 0;
        QString error;
    };

    // 导出单个 Markdown 文件
    static bool exportFile(const QString &markdownPath, const QString &pdfPath,
                           const Options &options, QString *errorMessage);

    // 导出已在内存中的 Markdown 正文（baseDir 用于解析相对图片路径）
    static bool exportMarkdown(const QString &markdown, const QString &baseDir,
                               const QString &pdfPath, const Options &options,
                               QString *errorMessage);

    // 递归导出目录下的全部 Markdown，合并为一个 PDF
    static Result exportDirectory(const QString &directoryPath, const QString &pdfPath,
                                  const Options &options);

private:
    PdfExporter() = delete;
};

#endif // PDFEXPORTER_H
