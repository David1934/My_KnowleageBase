#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QFont>
#include <QMainWindow>
#include <QString>

class QAction;
class QActionGroup;
class QEvent;
class QLabel;
class QMenu;
class QTabWidget;
class QTimer;
class QToolBar;
class AppSettings;
class EditorTab;
class FileTreeDock;
class KnowledgeBase;
class OutlineDock;
class SearchDock;
class TranslationManager;

// 应用主窗口
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(TranslationManager *translations, QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private slots:
    void openKnowledgeBase();
    void closeKnowledgeBase();
    void openNote(const QString &filePath);
    void openNoteFromDialog();
    void saveCurrentTab();
    void saveAllTabs();
    void exportCurrentNoteToPdf();
    void exportFolderToPdf();
    void exportPathToPdf(const QString &path);
    void closeTab(int index);
    void onCurrentTabChanged(int index);
    void onTreeNoteRenamed(const QString &oldPath, const QString &newPath);
    void onDeleteRequested(const QString &path);
    void openSearchResult(const QString &filePath, int line);
    void changeTheme(bool dark);
    void changeLanguage(const QString &code);
    void zoomIn();
    void zoomOut();
    void resetZoom();
    void showAbout();
    void updateOutline();
    void updateStatusBar();
    void updateActions();
    void updateWindowTitle();

private:
    void createDocks();
    void createActions();
    void createMenus();
    void createToolBar();
    void createStatusBar();
    void retranslateUi();
    void restoreSession();
    void saveSession();
    void applyTheme(bool dark);
    void applyEditorFontSize(int size);
    void refreshTabAppearance(EditorTab *tab);
    void updateTabTitle(EditorTab *tab);
    void closeTabsUnderPath(const QString &path);

    EditorTab *createTabForFile(const QString &filePath);
    void openNoteFile(const QString &filePath);
    void updateToolBarIcons();

    EditorTab *currentTab() const;
    EditorTab *findTabByPath(const QString &filePath) const;
    bool maybeSaveAll();
    bool maybeCloseTab(EditorTab *tab);

    TranslationManager *m_translations;
    KnowledgeBase *m_kb;
    AppSettings *m_settings;
    QTabWidget *m_tabs;
    FileTreeDock *m_treeDock;
    OutlineDock *m_outlineDock;
    SearchDock *m_searchDock;
    QTimer *m_outlineTimer;

    QAction *m_openKbAction;
    QAction *m_openNoteAction = nullptr;
    QAction *m_closeKbAction;
    QAction *m_newNoteAction;
    QAction *m_newFolderAction;
    QAction *m_saveAction;
    QAction *m_saveAllAction;
    QAction *m_exportNotePdfAction = nullptr;
    QAction *m_exportFolderPdfAction = nullptr;
    QAction *m_exitAction;
    QAction *m_undoAction;
    QAction *m_redoAction;
    QAction *m_cutAction;
    QAction *m_copyAction;
    QAction *m_pasteAction;
    QAction *m_selectAllAction;
    QAction *m_toggleTreeAction;
    QAction *m_toggleOutlineAction;
    QAction *m_toggleSearchAction;
    QAction *m_toggleSourceAction;
    QAction *m_togglePreviewAction;
    QAction *m_nativePreviewAction;
    QAction *m_webPreviewAction;
    QAction *m_toggleToolBarAction = nullptr;
    QMenu *m_previewEngineMenu = nullptr;
    QAction *m_lightThemeAction;
    QAction *m_darkThemeAction;
    QAction *m_zoomInAction;
    QAction *m_zoomOutAction;
    QAction *m_resetZoomAction;
    QAction *m_aboutAction;
    QActionGroup *m_themeGroup;
    QActionGroup *m_languageGroup = nullptr;
    QAction *m_systemLanguageAction = nullptr;

    QMenu *m_fileMenu = nullptr;
    QMenu *m_editMenu = nullptr;
    QMenu *m_viewMenu = nullptr;
    QMenu *m_themeMenu = nullptr;
    QMenu *m_languageMenu = nullptr;
    QMenu *m_helpMenu = nullptr;
    QToolBar *m_toolBar = nullptr;

    QLabel *m_pathLabel;
    QLabel *m_positionLabel;

    bool m_darkTheme = false;
    bool m_previewVisible = true;
    bool m_sourceVisible = true;
    QString m_previewBackend = QStringLiteral("native");
    QFont m_editorFont;
};

#endif // MAINWINDOW_H
