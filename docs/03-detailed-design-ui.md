# My_KnowleageBase 界面模块详细设计

## 1. 文档范围

本文描述 `src/ui` 下的界面结构、类职责、信号槽关系、状态管理与关键交互流程。核心服务见 `docs/02-detailed-design-core.md`。

```text
src/ui/
├── MainWindow.h / MainWindow.cpp
├── FileTreeDock.h / FileTreeDock.cpp
├── MarkdownFilterProxyModel.h / MarkdownFilterProxyModel.cpp
├── EditorTab.h / EditorTab.cpp
├── MarkdownEditor.h / MarkdownEditor.cpp
├── MarkdownHighlighter.h / MarkdownHighlighter.cpp
├── MarkdownPreview.h / MarkdownPreview.cpp
├── WebPreview.h / WebPreview.cpp（可选，需 QtWebEngine）
├── OutlineDock.h / OutlineDock.cpp
├── SearchDock.h / SearchDock.cpp
└── ToolBarIcons.h / ToolBarIcons.cpp（工具栏自绘图标）
```

---

## 2. 界面结构

### 2.1 对象树

```text
MainWindow (QMainWindow)
├── QMenuBar
├── QToolBar
├── FileTreeDock (QDockWidget, Left)
│   └── QTreeView
│       └── MarkdownFilterProxyModel
│           └── QFileSystemModel
├── OutlineDock (QDockWidget, Right)
│   └── QTreeWidget
├── SearchDock (QDockWidget, Bottom)
│   ├── QLineEdit / QCheckBox / QPushButton
│   ├── QLabel（统计）
│   └── QListWidget（结果）
├── QTabWidget（Central）
│   └── EditorTab × N
│       └── QSplitter
│           ├── MarkdownEditor（QPlainTextEdit）
│           └── MarkdownPreview（QTextBrowser）
└── QStatusBar
    ├── QLabel（相对路径）
    └── QLabel（行/列/字符）
```

### 2.2 主窗口状态

`MainWindow` 维护以下会话状态：

| 成员 | 类型 | 说明 |
| --- | --- | --- |
| `m_kb` | `KnowledgeBase*` | 当前知识库 |
| `m_tabs` | `QTabWidget*` | 笔记标签页容器 |
| `m_treeDock` | `FileTreeDock*` | 知识库树 |
| `m_outlineDock` | `OutlineDock*` | 大纲 |
| `m_searchDock` | `SearchDock*` | 搜索 |
| `m_settings` | `AppSettings*` | 配置 |
| `m_translations` | `TranslationManager*` | 语言加载与切换 |
| `m_darkTheme` | `bool` | 当前主题 |
| `m_previewVisible` | `bool` | 新标签页是否显示预览 |
| `m_sourceVisible` | `bool` | 新标签页是否显示源码（Markdown 编辑器） |
| `m_editorFont` | `QFont` | 编辑器等宽字体与字号 |
| `m_outlineTimer` | `QTimer*` | 大纲刷新防抖（250 ms） |

界面不保存笔记正文副本；正文始终由 `EditorTab` 内的 `QPlainTextEdit` 文档持有，保存时写入磁盘。

---

## 3. MainWindow（主窗口）

### 3.1 构造顺序

```text
读取 AppSettings
  -> 创建 QTabWidget（中央）
  -> 创建三个 QDockWidget
  -> 创建 QAction 并连接
  -> 组装菜单与工具栏
  -> 创建状态栏标签
  -> 恢复窗口几何/停靠状态
  -> 应用主题与编辑器字体
  -> 恢复知识库与标签页会话
  -> 刷新动作可用状态
```

先创建停靠面板再创建动作，保证动作的 `toggled` 连接到已存在的面板；恢复布局可能改变面板可见性，动作通过 `visibilityChanged` 反向同步勾选状态。

### 3.2 动作列表

| QAction | 快捷键 | 行为 |
| --- | --- | --- |
| 打开知识库 | `Ctrl+Shift+O` | 选择目录并打开 |
| 打开笔记... | `Ctrl+O` | 文件对话框多选 Markdown；可选择知识库内的文件或任意外部文件，外部文件同样支持编辑、预览、导出 |
| 关闭知识库 | 无 | 保存提示后关闭当前知识库 |
| 新建笔记 | `Ctrl+N` | 委托 `FileTreeDock::createNoteInteractive()` |
| 新建文件夹 | `Ctrl+Shift+N` | 委托 `FileTreeDock::createFolderInteractive()` |
| 保存 | `Ctrl+S` | 保存当前标签页 |
| 全部保存 | `Ctrl+Shift+S` | 保存所有已修改标签页 |
| 导出笔记为 PDF... | 无 | 将当前标签页内容（含未保存修改）导出为单个 PDF |
| 导出目录为 PDF... | 无 | 选择目录，递归合并全部 Markdown 为一个带目录页的 PDF |
| 退出 | `Ctrl+Q` | 触发关闭流程 |
| 撤销/重做/剪切/复制/粘贴/全选 | Qt 标准快捷键 | 作用于当前编辑器 |
| 知识库树 | `Ctrl+B` | 显示/隐藏树面板 |
| 大纲 | `Ctrl+Alt+O` | 显示/隐藏大纲面板 |
| 搜索 | `Ctrl+Shift+F` | 显示搜索面板并聚焦输入框 |
| 显示源码 | `Ctrl+Alt+S` | 切换所有标签页源码区（与“显示预览”至少保留一项） |
| 显示预览 | `Ctrl+P` | 切换所有标签页预览区（与“显示源码”至少保留一项） |
| 预览引擎 | 无 | `内置渲染` / `Chromium 渲染`；仅构建时启用 WebEngine 才显示 |
| 显示工具栏 | 无 | 显示/隐藏主工具栏；状态随窗口布局持久化 |
| 浅色主题 | 无 | 应用浅色 Fusion 调色板 |
| 深色主题 | 无 | 应用深色调色板 |
| 放大/缩小/重置 | `Ctrl++` / `Ctrl+-` / `Ctrl+0` | 调整编辑器字号 8–32 pt |
| 关于 | 无 | 显示版本与 Qt 版本 |
| 语言 | 无 | 视图 → 语言，切换后立即刷新界面 |

主工具栏为纯图标显示（`Qt::ToolButtonIconOnly`，图标 20×20）：新建笔记、保存、分隔线、显示源码、显示预览、搜索。图标由 `ToolBarIcons` 在运行期用 `QPainter` 在 24×24 网格上绘制（多尺寸 + DPR，不依赖 QtSvg 或图片资源），颜色取自调色板（常态 `ButtonText`、勾选态 `Highlight`），主题切换后自动重绘；动作文本仍用于菜单与悬停提示。

### 3.3 打开知识库流程

```text
用户选择目录
  -> 若已有知识库：先对全部标签页执行未保存检查
  -> 校验并打开新根目录
  -> 树模型 setRootPath
  -> 搜索面板更新知识库引用
  -> 记录 lastRoot
  -> 更新标题、动作状态、状态栏
```

如果用户在未保存提示中取消，则整个打开操作终止，原知识库保持不变。

### 3.4 打开笔记流程

```text
openNote(path)                      // 知识库树 / 预览内部链接
  -> 校验知识库已打开
  -> 校验文件存在、是文件、是 Markdown
  -> 校验路径位于知识库根目录内
  -> createTabForFile(path)

openNoteFile(path)                  // 文件对话框 / 会话恢复
  -> 校验文件存在、是 Markdown
  -> createTabForFile(path)         // 不限制在知识库根目录内

createTabForFile(path)
  -> 查找已打开标签页（规范化路径比较）
      -> 已存在：激活对应标签页
      -> 不存在：创建 EditorTab 并加载
  -> 应用预览可见性、主题、字体
  -> 更新标签标题、状态栏、大纲
```

路径比较使用 `QFileInfo::canonicalFilePath()`；文件尚未创建时回退到绝对路径。Windows 使用不区分大小写比较。

### 3.5 保存与关闭

#### 单标签页关闭

```text
isModified?
  ├─ 否 -> 直接关闭
  └─ 是 -> 提示 保存 / 不保存 / 取消
            ├─ 保存：save() 成功则关闭，失败则保留
            ├─ 不保存：关闭
            └─ 取消：保留
```

#### 退出应用

1. 遍历所有标签页执行未保存检查。
2. 任一标签页取消，则忽略关闭事件。
3. 全部通过后保存会话、窗口几何、停靠状态。
4. 接受关闭事件。

### 3.6 重命名同步

`FileTreeDock` 完成重命名后发出 `noteRenamed(oldPath, newPath)`。主窗口：

- 若标签页路径等于旧路径，更新为新路径。
- 若旧路径是目录，则把标签页路径中旧目录前缀替换为新目录前缀。
- 调用 `EditorTab::setFilePath()`，刷新预览基准目录。
- 更新标签标题、工具提示与状态栏。

重命名不改变编辑缓冲区内容，也不改变未保存状态。

### 3.7 删除流程

删除由主窗口执行，原因是要同时处理已打开标签页与未保存内容：

```text
树右键“删除”
  -> FileTreeDock 发出 deleteRequested(path)
  -> MainWindow 统计受影响的标签页
  -> 若存在未保存内容，提示删除后修改将丢失
  -> 确认“移入回收站”
  -> KnowledgeBase::deleteEntry()
  -> 关闭受影响标签页（不再重复提示）
  -> 树模型自动刷新
```

### 3.8 主题

- 启动时统一设置 `Fusion` 风格，避免三平台默认调色板差异。
- 浅色主题使用 `QApplication::style()->standardPalette()`。
- 深色主题显式设置 `Window`、`Base`、`Text`、`Button`、`Highlight`、`Link` 等角色。
- 切换主题时：
  1. 设置应用调色板。
  2. 遍历标签页调用 `EditorTab::setDarkTheme()`。
  3. 持久化 `ui/theme`。

### 3.9 缩放

- 基础字体：`QFontDatabase::systemFont(QFontDatabase::FixedFont)`。
- 默认字号来自设置，范围限制 8–32 pt。
- 缩放只改变编辑器与行号字体，不改变预览字体与界面字体。
- 修改后立即应用到全部标签页并持久化。

### 3.10 会话恢复

```text
启动
  -> 读取 kb/lastRoot
  -> 成功打开知识库？
      ├─ 否：清空 lastRoot，显示空主窗口
      └─ 是：恢复 session/openTabs
              -> 跳过不存在、非 Markdown、越界文件
              -> 逐个创建标签页
              -> 恢复 session/currentTab
```

会话恢复过程不弹出“文件不存在”提示，保证启动安静。

### 3.11 多语言

- 语言菜单由 `TranslationManager::supportedLanguages()` 动态生成，包含“跟随系统”和所有已登记语言。
- 用户切换语言时：
  1. `TranslationManager::load()` 安装/卸载 `QTranslator`；
  2. Qt 向所有控件发送 `QEvent::LanguageChange`；
  3. `MainWindow::changeEvent()` 调用 `retranslateUi()`；
  4. 主窗口重设动作/菜单/工具栏文本，并调用各停靠面板的 `retranslateUi()`；
  5. 语言选择写入 `QSettings` 的 `ui/language`。
- 新增常驻控件文本时，需要同步补充对应类的 `retranslateUi()`。
- 翻译文件命名、构建与新增语言步骤见 `docs/06-i18n.md`。

---

## 4. FileTreeDock（知识库树）

### 4.1 类接口

```cpp
class FileTreeDock : public QDockWidget
{
    Q_OBJECT
public:
    explicit FileTreeDock(QWidget *parent = nullptr);

    void setKnowledgeBase(KnowledgeBase *knowledgeBase);
    QString currentDirectory() const;

public slots:
    void createNoteInteractive();
    void createFolderInteractive();

signals:
    void noteOpenRequested(const QString &filePath);
    void noteRenamed(const QString &oldPath, const QString &newPath);
    void deleteRequested(const QString &path);

private slots:
    void onDoubleClicked(const QModelIndex &index);
    void showContextMenu(const QPoint &pos);
    void renameCurrent();
    void deleteCurrent();
    void revealCurrent();

private:
    QModelIndex currentSourceIndex() const;
    QString targetDirectory() const;

    QTreeView *m_tree;
    QFileSystemModel *m_model;
    MarkdownFilterProxyModel *m_proxy;
    KnowledgeBase *m_kb = nullptr;
};
```

### 4.2 模型组合

- `QFileSystemModel`：文件系统访问、异步加载、自动监听外部变化、平台图标。
- `MarkdownFilterProxyModel`：只保留目录与 Markdown 文件、隐藏点文件/点目录、目录优先排序。
- `QTreeView`：单列、隐藏表头、单选、禁止就地编辑。

```text
QTreeView -> MarkdownFilterProxyModel -> QFileSystemModel
```

### 4.3 过滤规则

`MarkdownFilterProxyModel::filterAcceptsRow()`：

1. 文件名以 `.` 开头 -> 拒绝。
2. 是目录 -> 接受（允许空目录作为分类）。
3. 是文件且扩展名属于 Markdown 集合 -> 接受。
4. 其他 -> 拒绝。

`lessThan()`：

1. 目录优先于文件。
2. 同类按显示名称排序。
3. 大小写不敏感。

### 4.4 当前目录判定

```text
当前选中项
  ├─ 目录 -> 该目录
  ├─ 文件 -> 文件所在目录
  └─ 无选中 -> 知识库根目录
```

“新建笔记”和“新建文件夹”均使用该目录作为父目录。

### 4.5 右键菜单

| 菜单项 | 启用条件 | 行为 |
| --- | --- | --- |
| 新建笔记 | 知识库已打开 | 输入名称，创建 `.md`，自动打开 |
| 新建文件夹 | 知识库已打开 | 输入名称，创建分类目录 |
| 重命名 | 选中非根节点 | 输入新名称，调用 `KnowledgeBase::renameEntry()` |
| 删除 | 选中非根节点 | 发出 `deleteRequested()`，由主窗口处理 |
| 导出为 PDF... | 选中任意节点 | 发出 `exportPdfRequested()`：文件导出单篇，目录合并导出 |
| 在文件管理器中显示 | 选中任意节点 | `QDesktopServices::openUrl()` |

### 4.6 双击行为

- 目录：展开/折叠。
- Markdown 文件：发出 `noteOpenRequested()`。
- 非 Markdown 文件默认不会出现在树中。
- 知识库根目录不作为可见根节点显示，其子项作为树的顶层项。

---

## 5. EditorTab（编辑标签页）

### 5.1 类接口

```cpp
class EditorTab : public QWidget
{
    Q_OBJECT
public:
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
    void setDarkTheme(bool dark);
    void applyEditorFont(const QFont &font);
    void goToLine(int line);
    void setFilePath(const QString &filePath);
    void refreshPreview();

signals:
    void modificationChanged(bool modified);
    void cursorPositionChanged(int line, int column);
    void contentChanged();
    void localFileRequested(const QString &filePath);   // 预览中的相对 Markdown 链接

private slots:
    void schedulePreview();

private:
    KnowledgeBase *m_kb;
    MarkdownEditor *m_editor;
    MarkdownPreview *m_preview;
    QSplitter *m_splitter;
    QTimer *m_previewTimer;
    QString m_filePath;
    bool m_loading = false;
};
```

### 5.2 布局

```text
EditorTab (QWidget)
└── QVBoxLayout（边距 0）
    └── QSplitter (Horizontal)
        ├── MarkdownEditor
        └── MarkdownPreview
```

- 默认两侧等宽，用户可拖动分隔条。
- 预览隐藏时，编辑器占满整个标签页。
- 预览重新显示时立即使用当前文本刷新。

### 5.3 加载流程

```text
openFile(path)
  -> KnowledgeBase::loadTextFile(path)
  -> m_loading = true
  -> MarkdownEditor::setPlainText(text)
  -> document()->setModified(false)
  -> m_loading = false
  -> m_filePath = path
  -> 立即刷新预览
```

`m_loading` 防止加载过程触发预览刷新与脏状态通知。

### 5.4 编辑与脏状态

- `QPlainTextEdit` 文档自带 `modified` 标志。
- 用户输入后 `modificationChanged` 通过 `EditorTab` 转发给主窗口。
- 主窗口在标签标题后追加 `*`。
- 保存成功后调用 `document()->setModified(false)`，标题自动去掉 `*`。
- 未保存关闭时由主窗口统一提示。

### 5.5 预览防抖

```text
textChanged
  -> 若 m_loading：忽略
  -> 否则启动 200 ms 单次定时器
  -> 定时器超时：renderMarkdown(toPlainText(), 文件所在目录)
```

防抖避免每个按键都重建文档；200 ms 在输入流畅度与预览实时性之间折中。

### 5.6 保存

```text
save()
  -> 校验 m_filePath 非空
  -> KnowledgeBase::saveTextFile(path, toPlainText())
  -> 成功：setModified(false)
  -> 失败：返回错误，主窗口提示
```

正文换行由 `toPlainText()` 统一为 `\n`。

### 5.7 外部重命名同步

`setFilePath(newPath)`：

- 更新 `m_filePath`。
- 刷新预览的基准目录（相对图片/链接解析依赖此目录）。
- 不修改正文，不改变脏状态。

---

## 6. MarkdownEditor（编辑器）

### 6.1 职责

- 基于 `QPlainTextEdit`，适合长文本。
- 左侧行号区域。
- 当前行高亮。
- 跳转到指定行。
- 字体与 Tab 宽度统一。
- `MarkdownHighlighter`（`QSyntaxHighlighter`）把 `#`～`######` 开头的 ATX 标题行加粗，围栏代码块内的 `#` 不加粗。

### 6.2 行号区域

内部类 `LineNumberArea : QWidget`（仅实现绘制，无信号槽）：

```text
MarkdownEditor
├── viewportMargins(left = 行号宽度)
└── LineNumberArea（覆盖在左侧边距）
```

绘制算法：

1. 获取 `firstVisibleBlock()`。
2. 使用 `blockBoundingGeometry()` 与 `contentOffset()` 计算顶部位置。
3. 逐个可见块绘制 1 基行号，右对齐。
4. 背景使用 `QPalette::AlternateBase`，文字使用 `QPalette::Dark` 或半透明文本色。
5. `updateRequest` 处理滚动（`dy != 0`）与局部重绘。

### 6.3 当前行高亮

- 使用 `QTextEdit::ExtraSelection`。
- `FullWidthSelection` 背景色为 `QPalette::AlternateBase`。
- 光标移动时重新设置。

### 6.4 跳转行

```cpp
void goToLine(int line);
```

- 行号参数为 1 基。
- 越界时定位到首行或末行。
- 设置光标到块首，调用 `centerCursor()` 居中显示。

### 6.5 字体与 Tab

- 字体由 `MainWindow` 统一设置。
- Tab 宽度为 4 个空格宽度，通过 `setTabStopDistance()` 设置。
- 不强制把 Tab 转换为空格，保持原始文本。

---

## 7. MarkdownPreview（预览）

### 7.1 职责

- 使用 `QTextBrowser` 展示 Markdown。
- 使用自研 `MarkdownRenderer`（参考 VNote/markdown-it 的 CommonMark 行为）把 Markdown 转为 HTML，再交给 `QTextDocument` 渲染。
- 设置文档基准 URL，使相对图片与相对链接可解析。
- 拦截链接点击，区分外链、本地 Markdown、本地其他文件与页内锚点。
- 支持深浅主题背景与配套预览 CSS。

### 7.2 渲染

```text
renderMarkdown(markdown, baseDir)
  -> 记录 m_markdown / m_baseDir
  -> document()->setBaseUrl(QUrl::fromLocalFile(baseDir + "/"))
  -> 记录当前滚动条位置
  -> document()->setDefaultStyleSheet(MarkdownRenderer::styleSheet(dark))
  -> document()->setHtml(MarkdownRenderer::toHtml(markdown, options))
  -> 恢复滚动条位置
```

### 7.3 链接路由

| 链接类型 | 处理 |
| --- | --- |
| `http://` / `https://` / `mailto:` | `QDesktopServices::openUrl()` |
| `#heading` | `scrollToAnchor(fragment)` |
| 相对 `.md` 文件 | 解析为绝对路径，发出 `localFileRequested()` |
| 相对图片/其他本地文件 | 使用系统默认程序打开 |
| 不存在的目标 | 交给系统处理或忽略 |

为了拦截点击，设置：

```cpp
setOpenLinks(false);
setOpenExternalLinks(false);
connect(this, &QTextBrowser::anchorClicked, this, &MarkdownPreview::onAnchorClicked);
```

### 7.4 主题

- 浅色：`Base=#ffffff`、`Text=#202124`、`Link=#1a73e8`。
- 深色：`Base=#1e1e1e`、`Text=#d4d4d4`、`Link=#6cb6ff`。
- 切换主题后重新渲染已缓存 Markdown，并尽量保持滚动位置。

### 7.5 渲染能力

`MarkdownRenderer` 覆盖以下能力：

- 块级：ATX/Setext 标题、段落、引用（可嵌套）、有序/无序/嵌套列表、任务列表、
  围栏代码块与缩进代码块、GFM 表格（对齐与斑马纹）、分隔线、脚注、Front Matter 忽略。
- 行内：粗体、斜体、删除线 `~~x~~`、高亮 `==x==`、上标 `^x^`、下标 `~x~`、
  行内代码、链接、引用式链接、图片（含 `=宽x高` 尺寸语法）、自动链接、裸链接、
  反斜杠转义、硬换行、白名单内联 HTML。
- 代码块：按语言对 C/C++、Python、JavaScript/TypeScript、JSON、Bash、CMake
  做轻量语法高亮（注释、字符串、数字、关键字）。
- 标题自动生成锚点，供页内跳转与大纲定位；**不提供自动章节编号**。

标题抽取与预览共用同一套块解析器（`MarkdownUtils::parseHeadings()` 委托给
`MarkdownRenderer::headings()`），因此大纲行号与预览内容保持一致。

暂不支持：数学公式、Mermaid/PlantUML、可交互复选框（使用 ☐/☑ 字符展示）、
完整 HTML 块。纯文本渲染不依赖 Qt 版本，Qt 5.12 起均可使用。

### 7.6 预览后端（可选 WebEngine）

内置预览基于 `QTextBrowser`，受 Qt 富文本 CSS 子集限制（不支持 `line-height`、
`border-radius` 等）。为此提供可选的 `WebPreview`（`QWebEngineView`）后端：

| 项 | 内置 `MarkdownPreview` | 可选 `WebPreview` |
| --- | --- | --- |
| 控件 | `QTextBrowser` | `QWebEngineView` |
| 解析 | `MarkdownRenderer` | 同左（单一解析来源） |
| 样式 | `MarkdownRenderer::styleSheet()` | `MarkdownRenderer::webStyleSheet()`（完整 CSS） |
| 编译条件 | 始终可用 | 构建时找到 `WebEngineWidgets` |
| 依赖 | 无 | Qt WebEngine 运行时 |

选择入口：视图 → 预览引擎 → `内置渲染` / `Chromium 渲染`，选择结果记录在
`editor/previewBackend`。未编译 WebEngine 时，菜单项不显示，`EditorTab::setPreviewMode()`
会回退到内置渲染。

`EditorTab` 通过 `PreviewMode` 在两种后端间切换，两者共用同一份 Markdown 文本与
基准目录；`WebPreview` 的导航策略与 `MarkdownPreview` 一致：页内锚点放行，本地
文件发出 `localFileRequested()`，外链交给系统浏览器。


---

## 8. OutlineDock（大纲）

### 8.1 类接口

```cpp
class OutlineDock : public QDockWidget
{
    Q_OBJECT
public:
    explicit OutlineDock(QWidget *parent = nullptr);
    void setHeadings(const QList<MarkdownHeading> &headings);

signals:
    void headingActivated(int line);

private:
    QTreeWidget *m_tree;
};
```

### 8.2 树构建算法

```text
stack = 空（元素为 level + QTreeWidgetItem*）
for heading in headings:
    while stack 非空 且 stack.last.level >= heading.level:
        stack.pop()
    if stack 为空:
        item = new QTreeWidgetItem(m_tree)
    else:
        item = new QTreeWidgetItem(stack.last.item)
    item.setText(heading.text)
    item.setData(line)
    stack.push(heading.level, item)
expandAll()
```

- 仅显示标题层级，不显示正文。
- 无标题时显示一个不可点击的占位项“（无标题）”。
- 点击条目发出 `headingActivated(line)`，主窗口转给当前编辑器跳转；`EditorTab::goToLine()` 同时按标题锚点滚动预览（内置渲染 `scrollToAnchor()`，Chromium 渲染执行 `scrollIntoView()`），因此仅显示预览、隐藏源码时同样能跳转。

### 8.3 刷新时机

- 切换标签页：立即刷新。
- 当前标签页内容变化：250 ms 防抖后刷新。
- 关闭全部标签页：清空大纲。

---

## 9. SearchDock（搜索面板）

### 9.1 类接口

```cpp
class SearchDock : public QDockWidget
{
    Q_OBJECT
public:
    explicit SearchDock(QWidget *parent = nullptr);

    void setKnowledgeBase(KnowledgeBase *knowledgeBase);
    void focusQuery();

signals:
    void searchResultActivated(const QString &filePath, int line);

private slots:
    void startSearch();
    void onResultsReady(const QList<SearchResult> &results);
    void onSearchFinished(int filesScanned, int matchesFound, bool truncated);

private:
    SearchService *m_service;
    KnowledgeBase *m_kb = nullptr;
    QLineEdit *m_queryEdit;
    QCheckBox *m_caseCheck;
    QPushButton *m_searchButton;
    QLabel *m_summary;
    QListWidget *m_results;
};
```

### 9.2 布局

```text
+--------------------------------------------------------------+
| [关键字输入框................] [ ] 区分大小写  [搜索]        |
| 找到 N 处匹配（扫描 M 个文件）                               |
| +----------------------------------------------------------+ |
| | 文件名:行号  行摘要                                       | |
| | ...                                                      | |
| +----------------------------------------------------------+ |
+--------------------------------------------------------------+
```

### 9.3 搜索流程

```text
回车 / 点击搜索
  -> 校验知识库已打开、关键字非空
  -> 禁用搜索按钮
  -> SearchService::search(root, query, caseSensitive)
  -> searchStarted：显示“搜索中...”
  -> resultsReady：填充 QListWidget
  -> searchFinished：恢复按钮，显示统计
  -> 双击结果：searchResultActivated(path, line)
```

### 9.4 结果项数据

每个 `QListWidgetItem`：

- 显示文本：`文件名:行号  行摘要`。
- `Qt::UserRole`：完整文件路径。
- `Qt::UserRole + 1`：行号。
- 工具提示：完整路径 + 摘要。

### 9.5 并发约束

- 搜索运行中，再次点击搜索直接忽略。
- 搜索结果回到 UI 线程后统一填充，避免工作线程操作控件。
- 搜索期间切换知识库时，旧结果可能到达；结果仍可点击，但主窗口会校验路径是否在当前知识库内。

---

## 10. 信号槽拓扑

```text
FileTreeDock::noteOpenRequested ──────────────> MainWindow::openNote
FileTreeDock::noteRenamed ────────────────────> MainWindow::onTreeNoteRenamed
FileTreeDock::deleteRequested ────────────────> MainWindow::onDeleteRequested
SearchDock::searchResultActivated ────────────> MainWindow::openSearchResult
OutlineDock::headingActivated ────────────────> EditorTab::goToLine（当前标签页）
EditorTab::modificationChanged ───────────────> MainWindow（更新标签标题/状态栏）
EditorTab::cursorPositionChanged ─────────────> MainWindow（更新状态栏）
EditorTab::contentChanged ────────────────────> MainWindow（防抖刷新大纲）
QTabWidget::currentChanged ───────────────────> MainWindow::onCurrentTabChanged
QTabWidget::tabCloseRequested ────────────────> MainWindow::closeTab
QAction::triggered ───────────────────────────> 各业务槽
QDockWidget::visibilityChanged ───────────────> 对应 QAction::setChecked
```

原则：

- 子控件不直接操作主窗口。
- 跨模块操作通过信号或公开方法完成。
- 主窗口是唯一持有知识库、全局状态与未保存决策的地方。

---

## 11. 状态与 UI 同步矩阵

| 事件 | 标签标题 | 状态栏 | 大纲 | 动作状态 | 会话 |
| --- | --- | --- | --- | --- | --- |
| 打开知识库 | 清空 | 重置 | 清空 | 刷新 | 记录根目录 |
| 打开笔记 | 新增 | 刷新 | 刷新 | 刷新 | 关闭窗口时记录 |
| 编辑正文 | 追加 `*` | 刷新字符数 | 防抖刷新 | 不变 | 不即时保存 |
| 保存 | 去掉 `*` | 刷新 | 不变 | 不变 | 不即时保存 |
| 切换标签 | 不变 | 刷新 | 刷新 | 刷新 | 关闭窗口时记录 |
| 关闭标签 | 移除 | 刷新 | 刷新/清空 | 刷新 | 关闭窗口时记录 |
| 重命名 | 更新 | 刷新 | 不变 | 不变 | 关闭窗口时记录 |
| 删除 | 移除相关 | 刷新 | 刷新/清空 | 刷新 | 关闭窗口时记录 |
| 切换主题 | 不变 | 不变 | 不变 | 勾选主题 | 即时记录 |
| 缩放 | 不变 | 不变 | 不变 | 不变 | 即时记录 |

---

## 12. 视觉与交互约定

- 使用 Fusion 风格，减少平台差异。
- 编辑区使用系统等宽字体，预览区使用系统界面字体。
- 行号区域背景与编辑区略有区分，不抢视觉焦点。
- 树中目录优先显示，便于分类浏览。
- 未保存状态使用标题 `*`，不使用弹窗打断输入。
- 搜索、删除等破坏性操作提供明确确认。
- 不使用动画或装饰性特效，保证桌面工具的效率感。

---

## 13. 已知限制与改进方向

| 限制 | 影响 | 改进 |
| --- | --- | --- |
| 预览使用 Qt 内置渲染 | 复杂 Markdown 支持有限 | 接入 cmark-gfm |
| 不监听已打开文件的外部修改 | 可能覆盖外部编辑 | 每标签页增加 `QFileSystemWatcher` |
| 搜索无索引 | 大知识库较慢 | SQLite FTS 索引 |
| 删除仅依赖回收站 | 某些 Linux 桌面环境可能不可用 | 提供永久删除的显式二次确认 |
| 无拖拽移动 | 不能通过树移动笔记 | 增加 `QDrag`/`dropMimeData` |
| 无自动保存 | 意外退出可能丢修改 | 定时快照与恢复文件 |

---

## 14. 构建配置对应关系

`CMakeLists.txt` 中 `APP_SOURCES` 包含本文列出的全部 `.h/.cpp`，并开启：

```cmake
set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 17)
```

链接：

```cmake
Qt${QT_VERSION_MAJOR}::Widgets
Qt${QT_VERSION_MAJOR}::Concurrent
```

平台属性：

- Windows：`WIN32_EXECUTABLE TRUE`
- macOS：`MACOSX_BUNDLE TRUE`
- Linux：普通可执行文件

详细构建命令见项目根目录 `README.md`。
