# My_KnowleageBase 核心模块详细设计

## 1. 文档范围

本文描述 `src/core` 下核心模块的类结构、接口、数据流、异常处理与关键算法。界面模块见 `docs/03-detailed-design-ui.md`。

```text
src/core/
├── AppSettings.h / AppSettings.cpp
├── KnowledgeBase.h / KnowledgeBase.cpp
├── MarkdownUtils.h / MarkdownUtils.cpp
├── MarkdownRenderer.h / MarkdownRenderer.cpp
├── PdfExporter.h / PdfExporter.cpp
├── SearchService.h / SearchService.cpp
└── TranslationManager.h / TranslationManager.cpp
```

---

## 2. KnowledgeBase（知识库服务）

### 2.1 职责

- 管理知识库根目录的生命周期（打开、关闭）。
- 对知识库内文件/目录执行受控的新建、重命名、删除。
- 提供 UTF-8 文本的原子读写。
- 防止路径越出知识库根目录。
- 通过信号通知界面知识库状态变化。

### 2.2 类定义

```cpp
class KnowledgeBase : public QObject
{
    Q_OBJECT
public:
    explicit KnowledgeBase(QObject *parent = nullptr);

    bool open(const QString &rootPath, QString *errorMessage = nullptr);
    void close();
    bool isOpen() const;
    QString rootPath() const;
    QString name() const;

    bool createNote(const QString &parentDir,
                    const QString &baseName,
                    QString *createdPath = nullptr,
                    QString *errorMessage = nullptr);
    bool createFolder(const QString &parentDir,
                      const QString &baseName,
                      QString *createdPath = nullptr,
                      QString *errorMessage = nullptr);
    bool renameEntry(const QString &path,
                     const QString &newName,
                     QString *newPath = nullptr,
                     QString *errorMessage = nullptr);
    bool deleteEntry(const QString &path, QString *errorMessage = nullptr);

    static bool loadTextFile(const QString &filePath,
                             QString *text,
                             QString *errorMessage = nullptr);
    static bool saveTextFile(const QString &filePath,
                             const QString &text,
                             QString *errorMessage = nullptr);
    static QString uniqueChildPath(const QString &parentDir,
                                   const QString &baseName,
                                   const QString &suffix);

signals:
    void opened(const QString &rootPath);
    void closed();

private:
    QString m_rootPath;
};
```

### 2.3 打开知识库 `open()`

处理步骤：

1. 将输入路径转换为绝对路径并清理。
2. 使用 `QFileInfo` 校验路径存在且为目录。
3. 使用 `canonicalFilePath()` 规范化，消除 `..` 与符号链接影响。
4. 校验目录可读；不可读时返回错误。
5. 保存 `m_rootPath`，发出 `opened(rootPath)`。

失败时通过 `errorMessage` 返回中文错误，不修改当前已打开的知识库。

### 2.4 关闭知识库 `close()`

- 清空 `m_rootPath`。
- 发出 `closed()` 信号。
- 不删除任何磁盘内容。

界面在关闭前负责处理未保存标签页。

### 2.5 新建笔记 `createNote()`

```text
校验知识库已打开
  -> 校验 parentDir 位于根目录内
  -> 清理 baseName，补全 .md
  -> uniqueChildPath() 生成不冲突路径
  -> QSaveFile 写入初始内容 "# <名称>\n\n"
  -> 返回 createdPath
```

关键规则：

- 空名称使用 `未命名`。
- 若用户输入已带 `.md`/`.markdown` 等扩展名，则保留。
- 非法字符替换为 `_`：`\ / : * ? " < > |` 与 ASCII 控制字符。
- 名称去除首尾空白；Windows 下同时去除结尾的点与空格。
- 不覆盖已有文件，冲突时自动追加序号。

### 2.6 新建目录 `createFolder()`

- 与新建笔记共享名称清理与越界校验。
- 使用 `QDir::mkdir()` 创建单层目录，不自动递归。
- 冲突时使用 `uniqueChildPath(parentDir, name, QString())` 生成 `名称 2` 等。

### 2.7 重命名 `renameEntry()`

```text
校验旧路径存在且位于根目录内
  -> 清理 newName
  -> 若旧路径是 Markdown 文件且新名称无扩展名，则补 .md
  -> 校验目标路径不存在
  -> 使用 QFile::rename() 完成文件/目录重命名
  -> 返回 newPath
```

注意：

- 目录重命名后，界面需要同步更新所有位于该目录下的已打开标签页路径。
- 不移动文件到其他目录；跨目录移动不属于 0.1.0 范围。

### 2.8 删除 `deleteEntry()`

- 先校验路径存在且非知识库根目录。
- 使用 `QFile::moveToTrash()` 移入系统回收站。
- 失败时返回错误，不做永久删除兜底，避免误删。
- 目录删除同样依赖回收站实现；若平台回收站不可用，提示用户手动处理。

### 2.9 原子读写

#### `loadTextFile()`

- `QFile::open(QIODevice::ReadOnly)`。
- 读取全部字节。
- 使用 `QString::fromUtf8()` 解码。
- 失败返回 `false` 与错误信息。

#### `saveTextFile()`

- 使用 `QSaveFile` 打开目标路径。
- 写入 `text.toUtf8()`。
- 调用 `commit()` 完成原子替换。
- 任一步失败均返回错误，原文件保持可用。

### 2.10 路径安全

```cpp
bool isInsideRoot(const QString &path) const;
```

实现要点：

- 根目录与目标路径均使用 `QDir::cleanPath()` + 绝对路径。
- 目标路径必须等于根目录或以“根目录 + `/`”开头。
- Windows 下使用 `Qt::CaseInsensitive` 比较，其他平台使用 `Qt::CaseSensitive`。
- 对不存在的新建目标，校验其父目录。
- 拒绝根目录本身的重命名与删除。

### 2.11 错误信息约定

| 场景 | 错误信息示例 |
| --- | --- |
| 路径不存在 | `目录不存在：<path>` |
| 不是目录 | `所选路径不是目录：<path>` |
| 目录不可读 | `目录不可读：<path>` |
| 未打开知识库 | `尚未打开知识库` |
| 路径越界 | `目标路径不在知识库内` |
| 名称非法 | `名称不能为空或仅包含非法字符` |
| 目标已存在 | `目标已存在：<path>` |
| 写入失败 | `无法写入文件：<path>` |
| 回收站失败 | `无法移入回收站：<path>` |

---

## 3. MarkdownUtils（Markdown 工具）

### 3.1 类定义

```cpp
struct MarkdownHeading
{
    int level = 1;      // 1..6
    QString text;       // 去除行内标记后的标题文本
    int line = 1;       // 1 基行号
};

class MarkdownUtils
{
public:
    static bool isMarkdownFile(const QString &filePath);
    static QString displayTitle(const QString &filePath);
    static QList<MarkdownHeading> parseHeadings(const QString &markdown);
    static QString stripInlineMarkdown(const QString &text);
};
```

### 3.2 扩展名判断

支持的扩展名（大小写不敏感）：

- `.md`
- `.markdown`
- `.mdown`
- `.mkd`

使用 `QFileInfo::suffix()` 与 `QString::compare(..., Qt::CaseInsensitive)`，不使用字符串 `endsWith`，避免 `file.md.bak` 被误判。

### 3.3 标题解析算法

标题解析已统一委托给 `MarkdownRenderer::headings()`，与预览使用同一套块解析器：

```text
MarkdownUtils::parseHeadings(markdown)
  -> MarkdownRenderer::headings(markdown)
       -> 预扫描：忽略 Front Matter、收集引用式链接与脚注定义
       -> 块解析：识别 ATX/Setext 标题、引用、列表、代码块、表格
       -> 丢弃围栏/缩进代码块中的 # 行
       -> 递归收集引用、列表项内的标题
       -> 记录 level / text / line(1 基)
```

这样可保证大纲文本、行号与预览结果一致，并支持 Setext 标题。

示例：

| Markdown | 解析结果 |
| --- | --- |
| `# 项目` | level=1, text=`项目` |
| `## **设计**` | level=2, text=`设计` |
| `[链接](https://x)` | text=`链接` |
| ` ``` ` 内的 `# 注释` | 忽略 |
| `####### 非法` | 不识别 |

### 3.4 行内标记清理

`stripInlineMarkdown()` 处理：

- 行内代码反引号。
- `**bold**`、`__bold__`、`*italic*`、`_italic_`、`~~strike~~`。
- `==highlight==`、`^sup^`、`~sub~`。
- `[text](url)` 保留 `text`。
- 图片 `![alt](url)` 保留 `alt`。
- 转义的 `\#` 等保留字符本身。
- 合并连续空白。

仅用于大纲显示与标题纯文本提取，不改变原始 Markdown 内容。

### 3.5 显示标题

`displayTitle(path)` 返回文件完整基本名（含扩展名之外的部分），例如：

- `RAII.md` -> `RAII`
- `C++ 智能指针.markdown` -> `C++ 智能指针`

---

## 4. SearchService（全文搜索）

### 4.1 职责

- 在知识库范围内递归搜索 Markdown 文本。
- 搜索结果包含文件路径、1 基行号、行摘要。
- 搜索在后台线程执行，通过 `QFutureWatcher` 回到 UI 线程。
- 限制结果数量与单文件大小，避免卡顿与内存膨胀。

### 4.2 数据结构

```cpp
struct SearchResult
{
    QString filePath;
    int line = 0;
    QString preview;
};

struct SearchOutcome
{
    QList<SearchResult> results;
    int filesScanned = 0;
    bool truncated = false;
};
```

### 4.3 类定义

```cpp
class SearchService : public QObject
{
    Q_OBJECT
public:
    explicit SearchService(QObject *parent = nullptr);

    bool isRunning() const;
    void search(const QString &rootPath,
                const QString &query,
                bool caseSensitive);

signals:
    void searchStarted();
    void resultsReady(const QList<SearchResult> &results);
    void searchFinished(int filesScanned, int matchesFound, bool truncated);

private:
    QFutureWatcher<SearchOutcome> m_watcher;

    static SearchOutcome runSearch(const QString &rootPath,
                                   const QString &query,
                                   bool caseSensitive);
};
```

### 4.4 线程模型

```text
SearchDock::startSearch()
        |
        v
SearchService::search()
        |
        | QtConcurrent::run(runSearch, ...)
        v
+-------------------------------+
| 工作线程：递归扫描、逐行匹配   |
| 不创建 QWidget、不访问 UI     |
+-------------------------------+
        |
        | QFutureWatcher::finished（UI 线程）
        v
resultsReady / searchFinished
        |
        v
SearchDock 填充结果列表
```

约束：

- 工作线程只使用 `QString`、`QFile`、`QDir` 等可重入 API。
- 不在工作线程弹出对话框。
- 同一时间只允许一个搜索任务；运行中再次点击搜索直接忽略。
- 搜索开始后界面按钮禁用，结束后恢复。

### 4.5 扫描算法

```text
scanDirectory(dir):
  entries = dir.entryInfoList(Files | Dirs | NoDotAndDotDot, Name)
  for entry in entries:
      if entry.fileName startsWith ".": continue
      if entry.isDir(): scanDirectory(entry.filePath()); continue
      if !MarkdownUtils::isMarkdownFile(entry.filePath()): continue
      if entry.size() > 5MB: continue
      filesScanned++
      text = UTF-8 readAll()
      for each line:
          if line contains query:
              results.append(filePath, lineNumber, preview)
              if results.size() >= 1000:
                  truncated = true; return
```

细节：

- 大小写选项通过 `QString::contains(query, cs ? Qt::CaseSensitive : Qt::CaseInsensitive)` 实现。
- 预览行使用 `simplified()` 合并空白，截断到 160 字符。
- 空查询直接返回空结果，不启动线程。
- 跳过隐藏文件与隐藏目录，减少 `.git` 等噪声。
- 单文件上限 5 MB，防止异常大文件拖慢扫描。
- 结果上限 1000，`truncated=true` 时界面提示结果被截断。

### 4.6 结果跳转

界面收到双击后：

1. 调用 `MainWindow::openNote(path)`。
2. 获取当前 `EditorTab`。
3. 调用 `MarkdownEditor::goToLine(line)`。
4. 编辑器定位到对应块并居中显示。

---

## 5. AppSettings（配置与会话）

### 5.1 职责

封装 `QSettings`，避免界面层散落字符串键；提供带默认值的读取方法。

### 5.2 类定义

```cpp
class AppSettings : public QObject
{
    Q_OBJECT
public:
    explicit AppSettings(QObject *parent = nullptr);

    QString lastRootPath() const;
    void setLastRootPath(const QString &path);

    QStringList sessionTabs() const;
    void setSessionTabs(const QStringList &paths);
    int sessionCurrentTab() const;
    void setSessionCurrentTab(int index);

    QString theme() const;              // "light" / "dark"
    void setTheme(const QString &theme);

    bool previewVisible() const;
    void setPreviewVisible(bool visible);

    int editorFontSize() const;
    void setEditorFontSize(int size);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
    QByteArray windowState() const;
    void setWindowState(const QByteArray &state);

    void sync();
};
```

### 5.3 键值表

| 键 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `kb/lastRoot` | QString | 空 | 上次知识库根目录 |
| `session/openTabs` | QStringList | 空 | 上次打开的笔记绝对路径 |
| `session/currentTab` | int | 0 | 当前标签页索引 |
| `ui/theme` | QString | `light` | 主题 |
| `editor/previewVisible` | bool | `true` | 预览区可见性 |
| `editor/fontSize` | int | `11` | 编辑器字号（pt） |
| `window/geometry` | QByteArray | 空 | 主窗口几何 |
| `window/state` | QByteArray | 空 | 主窗口停靠布局 |

### 5.4 组织与应用名

```cpp
QSettings m_settings;
// 构造：m_settings(QStringLiteral("My_KnowleageBase"),
//                  QStringLiteral("My_KnowleageBase"))
```

Windows 写入注册表，Linux/macOS 写入用户配置目录；Qt 自动处理路径差异。

### 5.5 会话恢复策略

- 只保存实际存在的 Markdown 文件路径。
- 恢复时逐个检查文件是否存在，不存在则跳过。
- 恢复标签页不弹出错误对话框，避免启动被打断。
- 当前标签页索引越界时回退到 0。

---

## 6. TranslationManager（多语言）

### 6.1 职责

- 解析当前应使用的语言（`MKB_LANG` → `QSettings` → 系统区域）。
- 从资源、源码目录或可执行文件目录加载 `mkb_<语言>.qm`。
- 安装/卸载 `QTranslator`，触发 Qt 的 `LanguageChange` 事件。
- 登记当前支持的语言列表，供界面动态生成语言菜单。

### 6.2 类定义

```cpp
class TranslationManager : public QObject
{
    Q_OBJECT
public:
    struct Language {
        QString code;
        QString nativeName;
    };

    explicit TranslationManager(QObject *parent = nullptr);

    static QString sourceLanguage();
    static QVector<Language> supportedLanguages();
    static QString systemLanguageCode();

    void loadSaved();
    bool load(const QString &code);

    QString currentLanguage() const;
    bool isTranslationLoaded() const;

signals:
    void languageChanged(const QString &code);

private:
    QTranslator *m_translator = nullptr;
    QString m_currentLanguage;
};
```

### 6.3 语言解析

- `zh_TW` / `zh_HK` / `zh_MO` → `zh_TW`。
- 其他 `zh_*` → `zh_CN`。
- 其他系统语言 → `en`。
- `zh_CN` 是源语言，选择时卸载翻译器，直接显示源码字符串。

### 6.4 `.qm` 查找顺序

```text
:/i18n
MKB_TRANSLATIONS_DIR（编译期写入的源码 translations 目录）
<exe>/translations
<exe>/../translations
<cwd>/translations
```

加载失败时保持当前语言不变，界面可提示用户检查 `.qm` 是否已生成。

### 6.5 与其他模块的关系

- 不依赖任何界面类；`MainWindow` 通过指针持有并在语言切换时调用 `load()`。
- 语言设置与 `AppSettings` 共用 `QSettings` 的 `ui/language` 键。
- 新增语言的完整操作步骤见 `docs/06-i18n.md`。

---

## 7. 核心模块依赖关系

```text
KnowledgeBase ──uses──> MarkdownUtils
      ^
      |
SearchService ──uses──> MarkdownUtils
      ^
      |
AppSettings（独立，仅依赖 Qt）
TranslationManager（独立，依赖 QtCore 的 QTranslator）

All core modules depend on QtCore / QtGui only（SearchService 额外依赖 QtConcurrent）。
```

约束：

- core 模块不包含任何 `QWidget` 头文件。
- core 模块不依赖 ui 模块，保证可单独复用与测试。
- `MarkdownUtils` 为无状态静态工具类，便于单元测试。

---

## 8. 异常与边界情况

| 场景 | 处理 |
| --- | --- |
| 根目录在运行中被删除 | 树模型自动清空；保存时返回文件不存在错误 |
| 打开无权限目录 | `open()` 返回失败，保留原知识库 |
| 新建时名称含 `/` | 替换为 `_`，不创建子目录 |
| 新建时同名 | 自动追加序号，不覆盖 |
| 重命名为已存在名称 | 返回错误，原文件不变 |
| 删除根目录 | 拒绝 |
| 读取非 UTF-8 文件 | 按 UTF-8 解码，非法字节替换为替代字符 |
| 搜索期间切换知识库 | 结果仍可能返回旧知识库；界面按路径过滤或重新搜索 |
| 大文件 | 跳过搜索；编辑仍允许打开 |

---

## 9. 后续可扩展点

- 将 `KnowledgeBase` 抽象为接口，增加数据库/远程存储实现。
- 为 `SearchService` 增加索引层（SQLite FTS5）与增量更新。
- 为 `MarkdownUtils` 增加 YAML Front Matter 解析。
- 为文件操作增加撤销/重做栈。
