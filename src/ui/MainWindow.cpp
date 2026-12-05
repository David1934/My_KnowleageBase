#include "ui/MainWindow.h"

#include "core/AppSettings.h"
#include "core/KnowledgeBase.h"
#include "core/MarkdownUtils.h"
#include "core/PdfExporter.h"
#include "core/TranslationManager.h"
#include "ui/EditorTab.h"
#include "ui/FileTreeDock.h"
#include "ui/MarkdownEditor.h"
#include "ui/MarkdownPreview.h"
#include "ui/OutlineDock.h"
#include "ui/SearchDock.h"
#include "ui/ToolBarIcons.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QColor>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QStyle>
#include <QSize>
#include <QTabWidget>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>

#ifndef MKB_VERSION
#define MKB_VERSION "0.1.0"
#endif

namespace {

Qt::CaseSensitivity pathCaseSensitivity()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}

QString normalizedPath(const QString &path)
{
    return QDir::fromNativeSeparators(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
}

bool samePath(const QString &left, const QString &right)
{
    return normalizedPath(left).compare(normalizedPath(right), pathCaseSensitivity()) == 0;
}

bool pathIsUnder(const QString &path, const QString &target, bool targetIsDirectory)
{
    if (!targetIsDirectory) return samePath(path, target);

    QString base = normalizedPath(target);
    if (!base.endsWith(QLatin1Char('/'))) base += QLatin1Char('/');
    return normalizedPath(path).startsWith(base, pathCaseSensitivity());
}

} // namespace

MainWindow::MainWindow(TranslationManager *translations, QWidget *parent)
    : QMainWindow(parent)
    , m_translations(translations)
    , m_kb(new KnowledgeBase(this))
    , m_settings(new AppSettings(this))
    , m_tabs(new QTabWidget(this))
    , m_treeDock(new FileTreeDock(this))
    , m_outlineDock(new OutlineDock(this))
    , m_searchDock(new SearchDock(this))
    , m_outlineTimer(new QTimer(this))
{
    setWindowTitle(QStringLiteral("My_KnowleageBase"));
    resize(1200, 800);

    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setDocumentMode(true);
    setCentralWidget(m_tabs);

    createDocks();
    createActions();
    createMenus();
    createToolBar();
    createStatusBar();

    m_treeDock->setKnowledgeBase(m_kb);
    m_searchDock->setKnowledgeBase(m_kb);

    connect(m_kb, &KnowledgeBase::opened, this, [this](const QString &) {
        m_settings->setLastRootPath(m_kb->rootPath());
        updateWindowTitle();
        updateActions();
        updateStatusBar();
    });
    connect(m_kb, &KnowledgeBase::closed, this, [this]() {
        updateWindowTitle();
        updateActions();
        updateStatusBar();
    });

    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::onCurrentTabChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);

    connect(m_treeDock, &FileTreeDock::noteOpenRequested, this, &MainWindow::openNote);
    connect(m_treeDock, &FileTreeDock::noteRenamed, this, &MainWindow::onTreeNoteRenamed);
    connect(m_treeDock, &FileTreeDock::deleteRequested, this, &MainWindow::onDeleteRequested);
    connect(m_treeDock, &FileTreeDock::exportPdfRequested, this, &MainWindow::exportPathToPdf);

    connect(m_outlineDock, &OutlineDock::headingActivated, this, [this](int line) {
        if (EditorTab *tab = currentTab()) tab->goToLine(line);
    });
    connect(m_searchDock, &SearchDock::searchResultActivated,
            this, &MainWindow::openSearchResult);

    m_outlineTimer->setSingleShot(true);
    m_outlineTimer->setInterval(250);
    connect(m_outlineTimer, &QTimer::timeout, this, &MainWindow::updateOutline);

    m_darkTheme = (m_settings->theme() == QStringLiteral("dark"));
    m_previewVisible = m_settings->previewVisible();
    m_sourceVisible = m_settings->sourceVisible();
    m_previewBackend = m_settings->previewBackend();
    if (m_previewBackend == QStringLiteral("web") && !EditorTab::isWebPreviewAvailable()) {
        m_previewBackend = QStringLiteral("native");
    }

    const QByteArray geometry = m_settings->windowGeometry();
    if (!geometry.isEmpty()) restoreGeometry(geometry);
    const QByteArray state = m_settings->windowState();
    if (!state.isEmpty()) restoreState(state);

    applyTheme(m_darkTheme);
    applyEditorFontSize(m_settings->editorFontSize());
    m_togglePreviewAction->setChecked(m_previewVisible);
    m_toggleSourceAction->setChecked(m_sourceVisible);
    m_nativePreviewAction->setChecked(m_previewBackend != QStringLiteral("web"));
    m_webPreviewAction->setChecked(m_previewBackend == QStringLiteral("web"));

    restoreSession();

    updateActions();
    updateStatusBar();
    updateWindowTitle();
}

MainWindow::~MainWindow() = default;

void MainWindow::createDocks()
{
    addDockWidget(Qt::LeftDockWidgetArea, m_treeDock);
    addDockWidget(Qt::RightDockWidgetArea, m_outlineDock);
    addDockWidget(Qt::BottomDockWidgetArea, m_searchDock);

    resizeDocks({m_treeDock, m_outlineDock}, {240, 240}, Qt::Horizontal);
    m_searchDock->hide();
}

void MainWindow::createActions()
{
    m_openKbAction = new QAction(tr("打开知识库..."), this);
    m_openKbAction->setShortcut(QStringLiteral("Ctrl+Shift+O"));
    connect(m_openKbAction, &QAction::triggered, this, &MainWindow::openKnowledgeBase);

    m_closeKbAction = new QAction(tr("关闭知识库"), this);
    connect(m_closeKbAction, &QAction::triggered, this, &MainWindow::closeKnowledgeBase);

    m_openNoteAction = new QAction(tr("打开笔记..."), this);
    m_openNoteAction->setShortcut(QStringLiteral("Ctrl+O"));
    connect(m_openNoteAction, &QAction::triggered, this, &MainWindow::openNoteFromDialog);

    m_newNoteAction = new QAction(tr("新建笔记"), this);
    m_newNoteAction->setShortcut(QStringLiteral("Ctrl+N"));
    connect(m_newNoteAction, &QAction::triggered,
            m_treeDock, &FileTreeDock::createNoteInteractive);

    m_newFolderAction = new QAction(tr("新建文件夹"), this);
    m_newFolderAction->setShortcut(QStringLiteral("Ctrl+Shift+N"));
    connect(m_newFolderAction, &QAction::triggered,
            m_treeDock, &FileTreeDock::createFolderInteractive);

    m_saveAction = new QAction(tr("保存"), this);
    m_saveAction->setShortcut(QStringLiteral("Ctrl+S"));
    connect(m_saveAction, &QAction::triggered, this, &MainWindow::saveCurrentTab);

    m_saveAllAction = new QAction(tr("全部保存"), this);
    m_saveAllAction->setShortcut(QStringLiteral("Ctrl+Shift+S"));
    connect(m_saveAllAction, &QAction::triggered, this, &MainWindow::saveAllTabs);

    m_exportNotePdfAction = new QAction(tr("导出笔记为 PDF..."), this);
    connect(m_exportNotePdfAction, &QAction::triggered,
            this, &MainWindow::exportCurrentNoteToPdf);

    m_exportFolderPdfAction = new QAction(tr("导出目录为 PDF..."), this);
    connect(m_exportFolderPdfAction, &QAction::triggered,
            this, &MainWindow::exportFolderToPdf);

    m_exitAction = new QAction(tr("退出"), this);
    m_exitAction->setShortcut(QStringLiteral("Ctrl+Q"));
    connect(m_exitAction, &QAction::triggered, this, &MainWindow::close);

    m_undoAction = new QAction(tr("撤销"), this);
    connect(m_undoAction, &QAction::triggered, this, [this]() {
        if (EditorTab *tab = currentTab()) tab->editor()->undo();
    });

    m_redoAction = new QAction(tr("重做"), this);
    connect(m_redoAction, &QAction::triggered, this, [this]() {
        if (EditorTab *tab = currentTab()) tab->editor()->redo();
    });

    m_cutAction = new QAction(tr("剪切"), this);
    connect(m_cutAction, &QAction::triggered, this, [this]() {
        if (EditorTab *tab = currentTab()) tab->editor()->cut();
    });

    m_copyAction = new QAction(tr("复制"), this);
    connect(m_copyAction, &QAction::triggered, this, [this]() {
        if (EditorTab *tab = currentTab()) tab->editor()->copy();
    });

    m_pasteAction = new QAction(tr("粘贴"), this);
    connect(m_pasteAction, &QAction::triggered, this, [this]() {
        if (EditorTab *tab = currentTab()) tab->editor()->paste();
    });

    m_selectAllAction = new QAction(tr("全选"), this);
    connect(m_selectAllAction, &QAction::triggered, this, [this]() {
        if (EditorTab *tab = currentTab()) tab->editor()->selectAll();
    });

    m_toggleTreeAction = new QAction(tr("知识库树"), this);
    m_toggleTreeAction->setCheckable(true);
    m_toggleTreeAction->setChecked(true);
    m_toggleTreeAction->setShortcut(QStringLiteral("Ctrl+B"));
    connect(m_toggleTreeAction, &QAction::toggled, m_treeDock, &QDockWidget::setVisible);
    connect(m_treeDock, &QDockWidget::visibilityChanged,
            m_toggleTreeAction, &QAction::setChecked);

    m_toggleOutlineAction = new QAction(tr("大纲"), this);
    m_toggleOutlineAction->setCheckable(true);
    m_toggleOutlineAction->setChecked(true);
    m_toggleOutlineAction->setShortcut(QStringLiteral("Ctrl+Alt+O"));
    connect(m_toggleOutlineAction, &QAction::toggled, m_outlineDock, &QDockWidget::setVisible);
    connect(m_outlineDock, &QDockWidget::visibilityChanged,
            m_toggleOutlineAction, &QAction::setChecked);

    m_toggleSearchAction = new QAction(tr("搜索"), this);
    m_toggleSearchAction->setCheckable(true);
    m_toggleSearchAction->setShortcut(QStringLiteral("Ctrl+Shift+F"));
    connect(m_toggleSearchAction, &QAction::toggled, this, [this](bool checked) {
        m_searchDock->setVisible(checked);
        if (checked) m_searchDock->focusQuery();
    });
    connect(m_searchDock, &QDockWidget::visibilityChanged,
            m_toggleSearchAction, &QAction::setChecked);

    m_togglePreviewAction = new QAction(tr("显示预览"), this);
    m_togglePreviewAction->setCheckable(true);
    m_togglePreviewAction->setShortcut(QStringLiteral("Ctrl+P"));
    connect(m_togglePreviewAction, &QAction::toggled, this, [this](bool checked) {
        if (!checked && !m_sourceVisible) {
            m_togglePreviewAction->setChecked(true);
            return;
        }
        m_previewVisible = checked;
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i))) {
                tab->setPreviewVisible(checked);
            }
        }
        m_settings->setPreviewVisible(checked);
    });

    m_toggleSourceAction = new QAction(tr("显示源码"), this);
    m_toggleSourceAction->setCheckable(true);
    m_toggleSourceAction->setShortcut(QStringLiteral("Ctrl+Alt+S"));
    connect(m_toggleSourceAction, &QAction::toggled, this, [this](bool checked) {
        if (!checked && !m_previewVisible) {
            m_toggleSourceAction->setChecked(true);
            return;
        }
        m_sourceVisible = checked;
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i))) {
                tab->setEditorVisible(checked);
            }
        }
        m_settings->setSourceVisible(checked);
    });

    auto *previewEngineGroup = new QActionGroup(this);
    previewEngineGroup->setExclusive(true);

    m_nativePreviewAction = new QAction(tr("内置渲染"), this);
    m_nativePreviewAction->setCheckable(true);
    previewEngineGroup->addAction(m_nativePreviewAction);
    connect(m_nativePreviewAction, &QAction::toggled, this, [this](bool checked) {
        if (!checked) return;
        m_previewBackend = QStringLiteral("native");
        m_settings->setPreviewBackend(m_previewBackend);
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i))) {
                tab->setPreviewMode(EditorTab::NativePreview);
            }
        }
    });

    m_webPreviewAction = new QAction(tr("Chromium 渲染"), this);
    m_webPreviewAction->setCheckable(true);
    previewEngineGroup->addAction(m_webPreviewAction);
    connect(m_webPreviewAction, &QAction::toggled, this, [this](bool checked) {
        if (!checked) return;
        m_previewBackend = QStringLiteral("web");
        m_settings->setPreviewBackend(m_previewBackend);
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i))) {
                tab->setPreviewMode(EditorTab::WebEnginePreview);
            }
        }
    });

    m_lightThemeAction = new QAction(tr("浅色主题"), this);
    m_lightThemeAction->setCheckable(true);
    connect(m_lightThemeAction, &QAction::triggered, this, [this]() { changeTheme(false); });

    m_darkThemeAction = new QAction(tr("深色主题"), this);
    m_darkThemeAction->setCheckable(true);
    connect(m_darkThemeAction, &QAction::triggered, this, [this]() { changeTheme(true); });

    m_themeGroup = new QActionGroup(this);
    m_themeGroup->setExclusive(true);
    m_themeGroup->addAction(m_lightThemeAction);
    m_themeGroup->addAction(m_darkThemeAction);

    m_zoomInAction = new QAction(tr("放大"), this);
    m_zoomInAction->setShortcut(QKeySequence::ZoomIn);
    connect(m_zoomInAction, &QAction::triggered, this, &MainWindow::zoomIn);

    m_zoomOutAction = new QAction(tr("缩小"), this);
    m_zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    connect(m_zoomOutAction, &QAction::triggered, this, &MainWindow::zoomOut);

    m_resetZoomAction = new QAction(tr("重置字号"), this);
    m_resetZoomAction->setShortcut(QStringLiteral("Ctrl+0"));
    connect(m_resetZoomAction, &QAction::triggered, this, &MainWindow::resetZoom);

    m_aboutAction = new QAction(tr("关于 My_KnowleageBase"), this);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::createMenus()
{
    m_fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    m_fileMenu->addAction(m_openKbAction);
    m_fileMenu->addAction(m_closeKbAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_openNoteAction);
    m_fileMenu->addAction(m_newNoteAction);
    m_fileMenu->addAction(m_newFolderAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_saveAction);
    m_fileMenu->addAction(m_saveAllAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_exportNotePdfAction);
    m_fileMenu->addAction(m_exportFolderPdfAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_exitAction);

    m_editMenu = menuBar()->addMenu(tr("编辑(&E)"));
    m_editMenu->addAction(m_undoAction);
    m_editMenu->addAction(m_redoAction);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_cutAction);
    m_editMenu->addAction(m_copyAction);
    m_editMenu->addAction(m_pasteAction);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_selectAllAction);

    m_viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    m_viewMenu->addAction(m_toggleTreeAction);
    m_viewMenu->addAction(m_toggleOutlineAction);
    m_viewMenu->addAction(m_toggleSearchAction);
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_toggleSourceAction);
    m_viewMenu->addAction(m_togglePreviewAction);
    if (EditorTab::isWebPreviewAvailable()) {
        m_previewEngineMenu = m_viewMenu->addMenu(tr("预览引擎"));
        m_previewEngineMenu->addAction(m_nativePreviewAction);
        m_previewEngineMenu->addAction(m_webPreviewAction);
    }
    m_viewMenu->addSeparator();

    m_themeMenu = m_viewMenu->addMenu(tr("主题"));
    m_themeMenu->addAction(m_lightThemeAction);
    m_themeMenu->addAction(m_darkThemeAction);

    m_languageMenu = m_viewMenu->addMenu(tr("语言"));
    m_languageGroup = new QActionGroup(this);
    m_languageGroup->setExclusive(true);

    m_systemLanguageAction = m_languageMenu->addAction(tr("跟随系统"));
    m_systemLanguageAction->setCheckable(true);
    m_systemLanguageAction->setData(QStringLiteral("system"));
    m_languageGroup->addAction(m_systemLanguageAction);

    const QVector<TranslationManager::Language> languages =
        TranslationManager::supportedLanguages();
    for (const TranslationManager::Language &language : languages) {
        QAction *action = m_languageMenu->addAction(language.nativeName);
        action->setCheckable(true);
        action->setData(language.code);
        m_languageGroup->addAction(action);
    }

    connect(m_languageGroup, &QActionGroup::triggered, this,
            [this](QAction *action) {
                if (action) changeLanguage(action->data().toString());
            });

    const QString savedLanguage = m_settings->language();
    const QList<QAction *> languageActions = m_languageGroup->actions();
    for (QAction *action : languageActions) {
        if (action->data().toString() == savedLanguage) {
            action->setChecked(true);
            break;
        }
    }

    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_zoomInAction);
    m_viewMenu->addAction(m_zoomOutAction);
    m_viewMenu->addAction(m_resetZoomAction);

    m_helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    m_helpMenu->addAction(m_aboutAction);
}

void MainWindow::createToolBar()
{
    m_toolBar = addToolBar(tr("主工具栏"));
    m_toolBar->setObjectName(QStringLiteral("MainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setIconSize(QSize(20, 20));
    m_toolBar->addAction(m_newNoteAction);
    m_toolBar->addAction(m_saveAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_toggleSourceAction);
    m_toolBar->addAction(m_togglePreviewAction);
    m_toolBar->addAction(m_toggleSearchAction);
    updateToolBarIcons();

    // 工具栏显隐：使用 QToolBar 自带的 toggleViewAction，勾选状态与可见性自动同步，
    // 可见性由 saveState()/restoreState() 随窗口状态一起持久化。
    m_toggleToolBarAction = m_toolBar->toggleViewAction();
    m_toggleToolBarAction->setText(tr("显示工具栏"));
    if (m_viewMenu) {
        m_viewMenu->addSeparator();
        m_viewMenu->addAction(m_toggleToolBarAction);
    }
}

void MainWindow::updateToolBarIcons()
{
    const QPalette palette = QApplication::palette();
    const QColor normal = palette.color(QPalette::ButtonText);
    const QColor accent = palette.color(QPalette::Highlight);

    m_newNoteAction->setIcon(ToolBarIcons::newNote(normal, accent));
    m_saveAction->setIcon(ToolBarIcons::save(normal, accent));
    m_toggleSourceAction->setIcon(ToolBarIcons::toggleSource(normal, accent));
    m_togglePreviewAction->setIcon(ToolBarIcons::togglePreview(normal, accent));
    m_toggleSearchAction->setIcon(ToolBarIcons::search(normal, accent));
}

void MainWindow::createStatusBar()
{
    m_pathLabel = new QLabel(this);
    m_positionLabel = new QLabel(this);
    statusBar()->addWidget(m_pathLabel, 1);
    statusBar()->addPermanentWidget(m_positionLabel);
    m_pathLabel->setText(tr("未打开笔记"));
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::changeLanguage(const QString &code)
{
    if (!m_translations) return;

    const bool useSystem = (code == QStringLiteral("system"));
    const QString resolved = useSystem
        ? TranslationManager::systemLanguageCode()
        : code;

    if (!m_translations->load(resolved)) {
        QMessageBox::warning(this, tr("语言"),
                             tr("无法加载语言文件：%1").arg(resolved));
        const QString saved = m_settings->language();
        const QList<QAction *> actions = m_languageGroup->actions();
        for (QAction *action : actions) {
            action->setChecked(action->data().toString() == saved);
        }
        return;
    }

    m_settings->setLanguage(code);
}

void MainWindow::retranslateUi()
{
    m_openKbAction->setText(tr("打开知识库..."));
    m_closeKbAction->setText(tr("关闭知识库"));
    m_openNoteAction->setText(tr("打开笔记..."));
    m_newNoteAction->setText(tr("新建笔记"));
    m_newFolderAction->setText(tr("新建文件夹"));
    m_saveAction->setText(tr("保存"));
    m_saveAllAction->setText(tr("全部保存"));
    m_exportNotePdfAction->setText(tr("导出笔记为 PDF..."));
    m_exportFolderPdfAction->setText(tr("导出目录为 PDF..."));
    m_exitAction->setText(tr("退出"));
    m_undoAction->setText(tr("撤销"));
    m_redoAction->setText(tr("重做"));
    m_cutAction->setText(tr("剪切"));
    m_copyAction->setText(tr("复制"));
    m_pasteAction->setText(tr("粘贴"));
    m_selectAllAction->setText(tr("全选"));
    m_toggleTreeAction->setText(tr("知识库树"));
    m_toggleOutlineAction->setText(tr("大纲"));
    m_toggleSearchAction->setText(tr("搜索"));
    m_togglePreviewAction->setText(tr("显示预览"));
    m_toggleSourceAction->setText(tr("显示源码"));
    m_nativePreviewAction->setText(tr("内置渲染"));
    m_webPreviewAction->setText(tr("Chromium 渲染"));
    if (m_toggleToolBarAction) m_toggleToolBarAction->setText(tr("显示工具栏"));
    if (m_previewEngineMenu) m_previewEngineMenu->setTitle(tr("预览引擎"));
    m_lightThemeAction->setText(tr("浅色主题"));
    m_darkThemeAction->setText(tr("深色主题"));
    m_zoomInAction->setText(tr("放大"));
    m_zoomOutAction->setText(tr("缩小"));
    m_resetZoomAction->setText(tr("重置字号"));
    m_aboutAction->setText(tr("关于 My_KnowleageBase"));

    if (m_fileMenu) m_fileMenu->setTitle(tr("文件(&F)"));
    if (m_editMenu) m_editMenu->setTitle(tr("编辑(&E)"));
    if (m_viewMenu) m_viewMenu->setTitle(tr("视图(&V)"));
    if (m_themeMenu) m_themeMenu->setTitle(tr("主题"));
    if (m_languageMenu) m_languageMenu->setTitle(tr("语言"));
    if (m_helpMenu) m_helpMenu->setTitle(tr("帮助(&H)"));
    if (m_systemLanguageAction) m_systemLanguageAction->setText(tr("跟随系统"));
    if (m_toolBar) m_toolBar->setWindowTitle(tr("主工具栏"));

    m_treeDock->retranslateUi();
    m_outlineDock->retranslateUi();
    m_searchDock->retranslateUi();

    updateStatusBar();
}

void MainWindow::openKnowledgeBase()
{
    const QString initialDir = m_kb->isOpen() ? m_kb->rootPath() : QDir::homePath();
    const QString directory = QFileDialog::getExistingDirectory(
        this, tr("打开知识库"), initialDir);
    if (directory.isEmpty()) return;

    if (m_kb->isOpen() && !maybeSaveAll()) return;

    QString errorMessage;
    if (!m_kb->open(directory, &errorMessage)) {
        QMessageBox::warning(this, tr("打开知识库"), errorMessage);
        return;
    }

    while (m_tabs->count() > 0) {
        QWidget *widget = m_tabs->widget(0);
        m_tabs->removeTab(0);
        widget->deleteLater();
    }
    m_outlineDock->setHeadings({});
    m_settings->setLastRootPath(m_kb->rootPath());
    updateWindowTitle();
    updateActions();
    updateStatusBar();
}

void MainWindow::closeKnowledgeBase()
{
    if (!m_kb->isOpen()) return;
    if (!maybeSaveAll()) return;

    while (m_tabs->count() > 0) {
        QWidget *widget = m_tabs->widget(0);
        m_tabs->removeTab(0);
        widget->deleteLater();
    }
    m_outlineDock->setHeadings({});

    m_kb->close();
    m_settings->setLastRootPath(QString());
    updateWindowTitle();
    updateActions();
    updateStatusBar();
}

void MainWindow::openNote(const QString &filePath)
{
    if (!m_kb->isOpen()) return;

    const QFileInfo info(filePath);
    if (!info.exists() || !info.isFile()) return;
    if (!MarkdownUtils::isMarkdownFile(filePath)) return;
    if (!m_kb->isInsideRoot(filePath)) return;

    createTabForFile(filePath);
}

void MainWindow::openNoteFromDialog()
{
    QString startDirectory;
    if (EditorTab *tab = currentTab()) {
        if (!tab->filePath().isEmpty()) {
            startDirectory = QFileInfo(tab->filePath()).absolutePath();
        }
    }
    if (startDirectory.isEmpty() && m_kb->isOpen()) {
        startDirectory = m_kb->rootPath();
    }

    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("打开笔记"), startDirectory,
        tr("Markdown 文件 (*.md *.markdown *.mdown *.mkd);;所有文件 (*)"));
    for (const QString &file : files) openNoteFile(file);
}

void MainWindow::openNoteFile(const QString &filePath)
{
    const QFileInfo info(filePath);
    if (!info.exists() || !info.isFile()) return;

    if (!MarkdownUtils::isMarkdownFile(filePath)) {
        QMessageBox::information(this, tr("打开笔记"),
                                 tr("只能打开 Markdown 文件：%1")
                                     .arg(QDir::toNativeSeparators(filePath)));
        return;
    }

    createTabForFile(filePath);
}

EditorTab *MainWindow::createTabForFile(const QString &filePath)
{
    if (EditorTab *existing = findTabByPath(filePath)) {
        m_tabs->setCurrentWidget(existing);
        return existing;
    }

    auto *tab = new EditorTab(m_kb, m_tabs);
    QString errorMessage;
    if (!tab->openFile(filePath, &errorMessage)) {
        QMessageBox::warning(this, tr("打开笔记"), errorMessage);
        delete tab;
        return nullptr;
    }

    refreshTabAppearance(tab);
    const int index = m_tabs->addTab(tab, tab->title());
    m_tabs->setTabToolTip(index, QDir::toNativeSeparators(tab->filePath()));

    connect(tab, &EditorTab::modificationChanged, this, [this, tab](bool) {
        updateTabTitle(tab);
        updateActions();
    });
    connect(tab, &EditorTab::cursorPositionChanged, this, [this, tab](int, int) {
        if (m_tabs->currentWidget() == tab) updateStatusBar();
    });
    connect(tab, &EditorTab::contentChanged, this, [this, tab]() {
        if (m_tabs->currentWidget() == tab) m_outlineTimer->start();
    });
    connect(tab, &EditorTab::localFileRequested, this, &MainWindow::openNote);

    m_tabs->setCurrentWidget(tab);
    updateTabTitle(tab);
    updateActions();
    return tab;
}

void MainWindow::saveCurrentTab()
{
    EditorTab *tab = currentTab();
    if (!tab) return;

    QString errorMessage;
    if (!tab->save(&errorMessage)) {
        QMessageBox::warning(this, tr("保存"), errorMessage);
        return;
    }
    updateTabTitle(tab);
    updateStatusBar();
}

void MainWindow::saveAllTabs()
{
    QString firstError;
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (!tab || !tab->isModified()) continue;

        QString errorMessage;
        if (!tab->save(&errorMessage)) {
            firstError = errorMessage;
            break;
        }
        updateTabTitle(tab);
    }

    if (!firstError.isEmpty()) {
        QMessageBox::warning(this, tr("全部保存"), firstError);
    }
    updateStatusBar();
}

void MainWindow::exportCurrentNoteToPdf()
{
    EditorTab *tab = currentTab();
    if (!tab || tab->filePath().isEmpty()) {
        QMessageBox::information(this, tr("导出为 PDF"), tr("当前没有打开的笔记。"));
        return;
    }

    const QFileInfo info(tab->filePath());
    const QString proposed = QDir(info.absolutePath())
                                 .filePath(info.completeBaseName() + QStringLiteral(".pdf"));
    const QString pdfPath = QFileDialog::getSaveFileName(
        this, tr("导出笔记为 PDF"), proposed, tr("PDF 文件 (*.pdf)"));
    if (pdfPath.isEmpty()) return;

    // 使用编辑器中的当前内容，未保存的修改也会被导出
    PdfExporter::Options options;
    QString errorMessage;
    if (!PdfExporter::exportMarkdown(tab->editor()->toPlainText(), info.absolutePath(),
                                     pdfPath, options, &errorMessage)) {
        QMessageBox::warning(this, tr("导出为 PDF"), errorMessage);
        return;
    }
    statusBar()->showMessage(tr("已导出 PDF：%1").arg(pdfPath), 6000);
}

void MainWindow::exportFolderToPdf()
{
    const QString startDir = m_kb->isOpen() ? m_kb->rootPath() : QString();
    const QString directory = QFileDialog::getExistingDirectory(
        this, tr("选择要导出的目录"), startDir);
    if (directory.isEmpty()) return;

    exportPathToPdf(directory);
}

void MainWindow::exportPathToPdf(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists()) return;

    QString proposed;
    if (info.isDir()) {
        proposed = QDir(info.absoluteFilePath())
                       .filePath(info.fileName() + QStringLiteral(".pdf"));
    } else {
        proposed = QDir(info.absolutePath())
                       .filePath(info.completeBaseName() + QStringLiteral(".pdf"));
    }

    const QString pdfPath = QFileDialog::getSaveFileName(
        this, tr("导出为 PDF"), proposed, tr("PDF 文件 (*.pdf)"));
    if (pdfPath.isEmpty()) return;

    PdfExporter::Options options;
    if (info.isDir()) {
        const PdfExporter::Result result =
            PdfExporter::exportDirectory(info.absoluteFilePath(), pdfPath, options);
        if (!result.ok) {
            QMessageBox::warning(this, tr("导出为 PDF"), result.error);
            return;
        }
        statusBar()->showMessage(
            tr("已导出 %1 篇笔记：%2").arg(result.fileCount).arg(pdfPath), 6000);
        return;
    }

    QString errorMessage;
    if (!PdfExporter::exportFile(info.absoluteFilePath(), pdfPath, options, &errorMessage)) {
        QMessageBox::warning(this, tr("导出为 PDF"), errorMessage);
        return;
    }
    statusBar()->showMessage(tr("已导出 PDF：%1").arg(pdfPath), 6000);
}

void MainWindow::closeTab(int index)
{
    auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(index));
    if (!tab) return;
    if (!maybeCloseTab(tab)) return;

    m_tabs->removeTab(index);
    tab->deleteLater();
    updateOutline();
    updateStatusBar();
    updateActions();
}

void MainWindow::onCurrentTabChanged(int)
{
    updateOutline();
    updateStatusBar();
    updateActions();
}

void MainWindow::onTreeNoteRenamed(const QString &oldPath, const QString &newPath)
{
    const bool isDirectory = QFileInfo(newPath).isDir();
    const QString oldNormalized = normalizedPath(oldPath);
    const QString newNormalized = normalizedPath(newPath);

    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (!tab) continue;

        const QString tabPath = tab->filePath();
        QString updatedPath;

        if (samePath(tabPath, oldPath)) {
            updatedPath = newPath;
        } else if (isDirectory && pathIsUnder(tabPath, oldPath, true)) {
            updatedPath = newNormalized + normalizedPath(tabPath).mid(oldNormalized.size());
        }

        if (!updatedPath.isEmpty()) {
            tab->setFilePath(updatedPath);
            updateTabTitle(tab);
        }
    }

    updateStatusBar();
    updateActions();
}

void MainWindow::onDeleteRequested(const QString &path)
{
    if (!m_kb->isOpen()) return;

    const QFileInfo info(path);
    const bool isDirectory = info.isDir();

    int affectedTabs = 0;
    bool hasUnsavedChanges = false;
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (!tab) continue;
        if (pathIsUnder(tab->filePath(), path, isDirectory)) {
            ++affectedTabs;
            if (tab->isModified()) hasUnsavedChanges = true;
        }
    }

    QString question = tr("确定将“%1”移入回收站？").arg(info.fileName());
    if (affectedTabs > 0) {
        question += tr("\n\n将同时关闭 %1 个已打开的笔记。").arg(affectedTabs);
    }
    if (hasUnsavedChanges) {
        question += tr("\n其中包含未保存的修改，删除后修改将丢失。");
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("删除"), question,
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    QString errorMessage;
    if (!m_kb->deleteEntry(path, &errorMessage)) {
        QMessageBox::warning(this, tr("删除"), errorMessage);
        return;
    }

    closeTabsUnderPath(path);
    updateOutline();
    updateStatusBar();
    updateActions();
}

void MainWindow::openSearchResult(const QString &filePath, int line)
{
    openNote(filePath);
    if (EditorTab *tab = findTabByPath(filePath)) {
        m_tabs->setCurrentWidget(tab);
        tab->goToLine(line);
    }
}

void MainWindow::changeTheme(bool dark)
{
    applyTheme(dark);
}

void MainWindow::zoomIn()
{
    const int currentSize = m_editorFont.pointSize() > 0 ? m_editorFont.pointSize() : 11;
    applyEditorFontSize(currentSize + 1);
}

void MainWindow::zoomOut()
{
    const int currentSize = m_editorFont.pointSize() > 0 ? m_editorFont.pointSize() : 11;
    applyEditorFontSize(currentSize - 1);
}

void MainWindow::resetZoom()
{
    applyEditorFontSize(11);
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("关于 My_KnowleageBase"),
        tr("<h3>My_KnowleageBase %1</h3>"
           "<p>基于 Markdown 文件与目录树的跨平台知识库管理工具。</p>"
           "<p>Qt 版本：%2</p>")
            .arg(QStringLiteral(MKB_VERSION), QString::fromLatin1(qVersion())));
}

void MainWindow::updateOutline()
{
    EditorTab *tab = currentTab();
    if (!tab) {
        m_outlineDock->setHeadings({});
        return;
    }
    m_outlineDock->setHeadings(MarkdownUtils::parseHeadings(tab->editor()->toPlainText()));
}

void MainWindow::updateStatusBar()
{
    EditorTab *tab = currentTab();
    if (!tab) {
        m_pathLabel->setText(tr("未打开笔记"));
        m_positionLabel->clear();
        return;
    }

    QString displayPath = tab->filePath();
    if (m_kb->isOpen() && m_kb->isInsideRoot(displayPath)) {
        displayPath = QDir(m_kb->rootPath()).relativeFilePath(displayPath);
    }
    m_pathLabel->setText(QDir::toNativeSeparators(displayPath));

    const QTextCursor cursor = tab->editor()->textCursor();
    const int characterCount = qMax(0, tab->editor()->document()->characterCount() - 1);
    m_positionLabel->setText(tr("行 %1，列 %2 | 字符 %3")
                                 .arg(cursor.blockNumber() + 1)
                                 .arg(cursor.positionInBlock() + 1)
                                 .arg(characterCount));
}

void MainWindow::updateActions()
{
    const bool knowledgeBaseOpen = m_kb->isOpen();
    const bool hasTab = currentTab() != nullptr;

    m_closeKbAction->setEnabled(knowledgeBaseOpen);
    m_newNoteAction->setEnabled(knowledgeBaseOpen);
    m_newFolderAction->setEnabled(knowledgeBaseOpen);

    m_saveAction->setEnabled(hasTab);
    m_saveAllAction->setEnabled(hasTab);
    m_exportNotePdfAction->setEnabled(hasTab);
    m_exportFolderPdfAction->setEnabled(knowledgeBaseOpen);
    m_undoAction->setEnabled(hasTab);
    m_redoAction->setEnabled(hasTab);
    m_cutAction->setEnabled(hasTab);
    m_copyAction->setEnabled(hasTab);
    m_pasteAction->setEnabled(hasTab);
    m_selectAllAction->setEnabled(hasTab);
}

void MainWindow::updateWindowTitle()
{
    if (m_kb->isOpen()) {
        setWindowTitle(QStringLiteral("My_KnowleageBase - %1").arg(m_kb->name()));
    } else {
        setWindowTitle(QStringLiteral("My_KnowleageBase"));
    }
}

void MainWindow::updateTabTitle(EditorTab *tab)
{
    if (!tab) return;

    const int index = m_tabs->indexOf(tab);
    if (index < 0) return;

    QString title = tab->title();
    if (title.isEmpty()) title = tr("未命名");
    if (tab->isModified()) title += QStringLiteral(" *");

    m_tabs->setTabText(index, title);
    m_tabs->setTabToolTip(index, QDir::toNativeSeparators(tab->filePath()));
}

void MainWindow::refreshTabAppearance(EditorTab *tab)
{
    if (!tab) return;
    tab->setPreviewVisible(m_previewVisible);
    tab->setEditorVisible(m_sourceVisible);
    tab->setPreviewMode(m_previewBackend == QStringLiteral("web")
                            ? EditorTab::WebEnginePreview
                            : EditorTab::NativePreview);
    tab->setDarkTheme(m_darkTheme);
    tab->applyEditorFont(m_editorFont);
}

EditorTab *MainWindow::currentTab() const
{
    return qobject_cast<EditorTab *>(m_tabs->currentWidget());
}

EditorTab *MainWindow::findTabByPath(const QString &filePath) const
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (tab && samePath(tab->filePath(), filePath)) return tab;
    }
    return nullptr;
}

bool MainWindow::maybeSaveAll()
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (!tab) continue;
        if (!maybeCloseTab(tab)) return false;
    }
    return true;
}

bool MainWindow::maybeCloseTab(EditorTab *tab)
{
    if (!tab || !tab->isModified()) return true;

    const QMessageBox::StandardButton answer = QMessageBox::warning(
        this, tr("未保存的修改"),
        tr("是否保存对“%1”的修改？").arg(tab->title()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);

    if (answer == QMessageBox::Cancel) return false;
    if (answer == QMessageBox::Discard) return true;

    QString errorMessage;
    if (!tab->save(&errorMessage)) {
        QMessageBox::warning(this, tr("保存"), errorMessage);
        return false;
    }
    updateTabTitle(tab);
    return true;
}

void MainWindow::closeTabsUnderPath(const QString &path)
{
    const bool isDirectory = QFileInfo(path).isDir();

    for (int i = m_tabs->count() - 1; i >= 0; --i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (!tab) continue;
        if (!pathIsUnder(tab->filePath(), path, isDirectory)) continue;

        m_tabs->removeTab(i);
        tab->deleteLater();
    }
}

void MainWindow::applyTheme(bool dark)
{
    m_darkTheme = dark;

    QPalette palette;
    if (dark) {
        palette.setColor(QPalette::Window, QColor(0x2b, 0x2b, 0x2b));
        palette.setColor(QPalette::WindowText, QColor(0xe0, 0xe0, 0xe0));
        palette.setColor(QPalette::Base, QColor(0x1e, 0x1e, 0x1e));
        palette.setColor(QPalette::AlternateBase, QColor(0x30, 0x30, 0x30));
        palette.setColor(QPalette::ToolTipBase, QColor(0x2b, 0x2b, 0x2b));
        palette.setColor(QPalette::ToolTipText, QColor(0xe0, 0xe0, 0xe0));
        palette.setColor(QPalette::Text, QColor(0xd4, 0xd4, 0xd4));
        palette.setColor(QPalette::Button, QColor(0x2b, 0x2b, 0x2b));
        palette.setColor(QPalette::ButtonText, QColor(0xe0, 0xe0, 0xe0));
        palette.setColor(QPalette::BrightText, QColor(0xff, 0x6b, 0x6b));
        palette.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xbf));
        palette.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
        palette.setColor(QPalette::Link, QColor(0x6c, 0xb6, 0xff));
        palette.setColor(QPalette::LinkVisited, QColor(0x6c, 0xb6, 0xff));
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
        palette.setColor(QPalette::PlaceholderText, QColor(0x9a, 0x9a, 0x9a));
#endif
    } else {
        palette = QApplication::style()->standardPalette();
    }

    qApp->setPalette(palette);
    updateToolBarIcons();

    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i))) {
            tab->setDarkTheme(dark);
        }
    }

    if (m_lightThemeAction) m_lightThemeAction->setChecked(!dark);
    if (m_darkThemeAction) m_darkThemeAction->setChecked(dark);
    m_settings->setTheme(dark ? QStringLiteral("dark") : QStringLiteral("light"));
}

void MainWindow::applyEditorFontSize(int size)
{
    size = qBound(8, size, 32);
    m_editorFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_editorFont.setPointSize(size);

    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i))) {
            tab->applyEditorFont(m_editorFont);
        }
    }
    m_settings->setEditorFontSize(size);
}

void MainWindow::restoreSession()
{
    const QString lastRoot = m_settings->lastRootPath();
    if (!lastRoot.isEmpty()) {
        QString errorMessage;
        if (!m_kb->open(lastRoot, &errorMessage)) {
            m_settings->setLastRootPath(QString());
        }
    }

    // 恢复标签页：知识库内的笔记与通过“打开笔记”打开的外部文件都恢复
    const QStringList paths = m_settings->sessionTabs();
    for (const QString &path : paths) {
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile()) continue;
        createTabForFile(path);
    }

    const int currentIndex = m_settings->sessionCurrentTab();
    if (currentIndex >= 0 && currentIndex < m_tabs->count()) {
        m_tabs->setCurrentIndex(currentIndex);
    }
}

void MainWindow::saveSession()
{
    QStringList paths;
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(m_tabs->widget(i));
        if (tab && QFileInfo::exists(tab->filePath())) {
            paths.append(tab->filePath());
        }
    }

    m_settings->setSessionTabs(paths);
    m_settings->setSessionCurrentTab(m_tabs->currentIndex());
    m_settings->setLastRootPath(m_kb->rootPath());
    m_settings->setWindowGeometry(saveGeometry());
    m_settings->setWindowState(saveState());
    m_settings->setTheme(m_darkTheme ? QStringLiteral("dark") : QStringLiteral("light"));
    m_settings->setPreviewVisible(m_previewVisible);
    m_settings->setSourceVisible(m_sourceVisible);
    m_settings->setEditorFontSize(m_editorFont.pointSize() > 0 ? m_editorFont.pointSize() : 11);
    m_settings->sync();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!maybeSaveAll()) {
        event->ignore();
        return;
    }
    saveSession();
    event->accept();
}
