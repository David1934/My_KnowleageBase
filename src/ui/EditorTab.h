#ifndef EDITORTAB_H
#define EDITORTAB_H

#include <QFont>
#include <QWidget>

class QSplitter;
class QTimer;
class KnowledgeBase;
class MarkdownEditor;
class MarkdownPreview;
class WebPreview;

// 单篇笔记的编辑标签页（编辑 + 预览）
class EditorTab : public QWidget
{
    Q_OBJECT

public:
    // 预览后端：内置 QTextBrowser / QtWebEngine
    enum PreviewMode
    {
        NativePreview = 0,
        WebEnginePreview = 1
    };

    explicit EditorTab(KnowledgeBase *knowledgeBase, QWidget *parent = nullptr);

    bool openFile(const QString &filePath, QString *errorMessage = nullptr);
    bool save(QString *errorMessage = nullptr);
    bool isModified() const;

    QString filePath() const;
    QString title() const;

    MarkdownEditor *editor() const;
    MarkdownPreview *preview() const;

    void setPreviewVisible(bool visible);
    bool isPreviewVisible() const;
    void setEditorVisible(bool visible);
    bool isEditorVisible() const;
    void setPreviewMode(int mode);
    int previewMode() const;
    static bool isWebPreviewAvailable();
    void setDarkTheme(bool dark);
    void applyEditorFont(const QFont &font);
    void goToLine(int line);
    void setFilePath(const QString &filePath);
    void refreshPreview();

signals:
    void modificationChanged(bool modified);
    void cursorPositionChanged(int line, int column);
    void contentChanged();
    void localFileRequested(const QString &filePath);

private slots:
    void schedulePreview();
    void updateCursorPosition();

private:
    KnowledgeBase *m_kb;
    MarkdownEditor *m_editor;
    MarkdownPreview *m_preview;
#ifdef MKB_HAS_WEBENGINE
    WebPreview *m_webPreview = nullptr;
#endif
    QSplitter *m_splitter;
    QTimer *m_previewTimer;
    QString m_filePath;
    bool m_loading = false;
    bool m_previewVisible = true;
    bool m_editorVisible = true;
    int m_previewMode = NativePreview;
    bool m_dark = false;
};

#endif // EDITORTAB_H
