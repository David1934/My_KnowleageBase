#include "ui/EditorTab.h"

#include "core/KnowledgeBase.h"
#include "core/MarkdownRenderer.h"
#include "core/MarkdownUtils.h"
#include "ui/MarkdownEditor.h"
#include "ui/MarkdownPreview.h"
#ifdef MKB_HAS_WEBENGINE
#include "ui/WebPreview.h"
#endif

#include <QFileInfo>
#include <QSplitter>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>

EditorTab::EditorTab(KnowledgeBase *knowledgeBase, QWidget *parent)
    : QWidget(parent)
    , m_kb(knowledgeBase)
    , m_editor(new MarkdownEditor(this))
    , m_preview(new MarkdownPreview(this))
    , m_splitter(new QSplitter(Qt::Horizontal, this))
    , m_previewTimer(new QTimer(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_splitter->addWidget(m_editor);
    m_splitter->addWidget(m_preview);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    layout->addWidget(m_splitter);

    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(200);

    connect(m_editor, &QPlainTextEdit::textChanged, this, [this]() {
        if (m_loading) return;
        emit contentChanged();
        schedulePreview();
    });
    connect(m_editor->document(), &QTextDocument::modificationChanged, this,
            [this](bool modified) {
                if (!m_loading) emit modificationChanged(modified);
            });
    connect(m_editor, &QPlainTextEdit::cursorPositionChanged,
            this, &EditorTab::updateCursorPosition);
    connect(m_previewTimer, &QTimer::timeout, this, &EditorTab::refreshPreview);
    connect(m_preview, &MarkdownPreview::localFileRequested,
            this, &EditorTab::localFileRequested);
}

bool EditorTab::openFile(const QString &filePath, QString *errorMessage)
{
    QString text;
    if (!KnowledgeBase::loadTextFile(filePath, &text, errorMessage)) {
        return false;
    }

    m_loading = true;
    m_editor->setPlainText(text);
    m_editor->document()->setModified(false);
    m_loading = false;

    m_filePath = filePath;
    refreshPreview();
    emit modificationChanged(false);
    return true;
}

bool EditorTab::save(QString *errorMessage)
{
    if (m_filePath.isEmpty()) {
        if (errorMessage) *errorMessage = tr("文件路径为空");
        return false;
    }
    if (!KnowledgeBase::saveTextFile(m_filePath, m_editor->toPlainText(), errorMessage)) {
        return false;
    }
    m_editor->document()->setModified(false);
    return true;
}

bool EditorTab::isModified() const
{
    return m_editor->document()->isModified();
}

QString EditorTab::filePath() const
{
    return m_filePath;
}

QString EditorTab::title() const
{
    return MarkdownUtils::displayTitle(m_filePath);
}

MarkdownEditor *EditorTab::editor() const
{
    return m_editor;
}

MarkdownPreview *EditorTab::preview() const
{
    return m_preview;
}

void EditorTab::setPreviewVisible(bool visible)
{
    m_previewVisible = visible;
    m_preview->setVisible(visible && m_previewMode == NativePreview);
#ifdef MKB_HAS_WEBENGINE
    if (m_webPreview) {
        m_webPreview->setVisible(visible && m_previewMode == WebEnginePreview);
    }
#endif
    if (visible) refreshPreview();
}

bool EditorTab::isPreviewVisible() const
{
    return m_previewVisible;
}

bool EditorTab::isWebPreviewAvailable()
{
#ifdef MKB_HAS_WEBENGINE
    return true;
#else
    return false;
#endif
}

void EditorTab::setPreviewMode(int mode)
{
    if (mode != WebEnginePreview || !isWebPreviewAvailable()) {
        mode = NativePreview;
    }
    m_previewMode = mode;

#ifdef MKB_HAS_WEBENGINE
    if (m_previewMode == WebEnginePreview && !m_webPreview) {
        m_webPreview = new WebPreview(this);
        m_splitter->insertWidget(2, m_webPreview);
        m_splitter->setStretchFactor(2, 1);
        connect(m_webPreview, &WebPreview::localFileRequested,
                this, &EditorTab::localFileRequested);
        m_webPreview->setDarkTheme(m_dark);
    }
    if (m_webPreview) {
        m_webPreview->setVisible(m_previewVisible && m_previewMode == WebEnginePreview);
    }
#endif

    m_preview->setVisible(m_previewVisible && m_previewMode == NativePreview);
    if (m_previewVisible) refreshPreview();
}

int EditorTab::previewMode() const
{
    return m_previewMode;
}

void EditorTab::setEditorVisible(bool visible)
{
    m_editorVisible = visible;
    m_editor->setVisible(visible);
}

bool EditorTab::isEditorVisible() const
{
    return m_editorVisible;
}

void EditorTab::setDarkTheme(bool dark)
{
    m_dark = dark;
    m_preview->setDarkTheme(dark);
#ifdef MKB_HAS_WEBENGINE
    if (m_webPreview) m_webPreview->setDarkTheme(dark);
#endif
}

void EditorTab::applyEditorFont(const QFont &font)
{
    m_editor->setEditorFont(font);
}

void EditorTab::goToLine(int line)
{
    m_editor->goToLine(line);

    // 同步滚动预览：找到该行对应的章节锚点，让预览跳到同一章节，
    // 这样只显示预览（源码隐藏）时，点击大纲也能跳转。
    if (!m_previewVisible) return;

    const QList<MarkdownHeading> headings =
        MarkdownRenderer::headings(m_editor->toPlainText());
    QString anchor;
    for (const MarkdownHeading &heading : headings) {
        if (heading.line > line) break;
        anchor = heading.anchor;
    }
    if (anchor.isEmpty()) return;

#ifdef MKB_HAS_WEBENGINE
    if (m_previewMode == WebEnginePreview && m_webPreview) {
        m_webPreview->scrollToAnchor(anchor);
        return;
    }
#endif
    m_preview->scrollToAnchor(anchor);
}

void EditorTab::setFilePath(const QString &filePath)
{
    m_filePath = filePath;
    refreshPreview();
}

void EditorTab::refreshPreview()
{
    if (!m_previewVisible || m_filePath.isEmpty()) return;
    const QString baseDir = QFileInfo(m_filePath).absolutePath();
#ifdef MKB_HAS_WEBENGINE
    if (m_previewMode == WebEnginePreview && m_webPreview) {
        m_webPreview->renderMarkdown(m_editor->toPlainText(), baseDir, m_dark);
        return;
    }
#endif
    m_preview->renderMarkdown(m_editor->toPlainText(), baseDir);
}

void EditorTab::schedulePreview()
{
    if (m_previewVisible) {
        m_previewTimer->start();
    }
}

void EditorTab::updateCursorPosition()
{
    const QTextCursor cursor = m_editor->textCursor();
    emit cursorPositionChanged(cursor.blockNumber() + 1, cursor.positionInBlock() + 1);
}
