# My_KnowleageBase 开发历史

> 一个基于 Markdown 文件与目录树的跨平台知识库管理工具，使用 Qt 实现，同一套源码面向 Windows / Linux / macOS。

| 项目 | 内容 |
| --- | --- |
| 工程名称 | My_KnowleageBase（名称拼写固定为 Knowleage） |
| 工程路径 | `C:\Users\david.chen\Documents\Trae-CN\default\My_KnowleageBase` |
| 技术栈 | C++17、Qt Widgets（Qt 5.12+ / Qt 6.x）、CMake + qmake 双构建 |
| 开发周期 | 2026-11-08 ～ 2026-12-05 |
| 记录范围 | 从项目立项到工具栏图标化的全部主要需求，共 18 个阶段 |

## 说明

- 本文按“一次用户请求 = 一个阶段”组织，每节包含**用户请求**与**处理结果**两部分。
- 早期请求的文字依据会话记忆整理；中后期请求尽量保留原始表述。
- 用户当时上传的截图已原图复制到 `docs/images/development-history/`，文中按原始分辨率展示，未做压缩。
- 项目全程在无 Qt 工具链的环境中进行静态开发，除特别说明外，构建验证均由用户在本地完成。

## 目录

1. [项目立项与初始工程生成](#阶段-1项目立项与初始工程生成)
2. [构建环境搭建指南](#阶段-2构建环境搭建指南)
3. [关于纯代码 UI 的说明](#阶段-3关于纯代码-ui-的说明)
4. [qmake 工程与 Release/Debug 双构建](#阶段-4qmake-工程与-releasedebug-双构建)
5. [Qt 5.15 以下兼容性修复](#阶段-5qt-515-以下兼容性修复)
6. [多语言国际化](#阶段-6多语言国际化)
7. [移植 VNote 的 Markdown 渲染](#阶段-7移植-vnote-的-markdown-渲染)
8. [MinGW 嵌套结构体报错修复](#阶段-8mingw-嵌套结构体报错修复)
9. [旧构建缓存导致的连锁报错排查](#阶段-9旧构建缓存导致的连锁报错排查)
10. [预览样式对齐 VNote](#阶段-10预览样式对齐-vnote)
11. [源码/预览切换与 WebEngine 可选后端](#阶段-11源码预览切换与-webengine-可选后端)
12. [WebEngine 构建期检测与工具栏显隐](#阶段-12webengine-构建期检测与工具栏显隐)
13. [PDF 导出](#阶段-13pdf-导出)
14. [标题加粗与应用图标](#阶段-14标题加粗与应用图标)
15. [大纲点击同步预览跳转](#阶段-15大纲点击同步预览跳转)
16. [打开笔记功能](#阶段-16打开笔记功能)
17. [工具栏改为纯图标](#阶段-17工具栏改为纯图标)
18. [整理开发历史文档](#阶段-18整理开发历史文档)

---

## 阶段 1｜项目立项与初始工程生成

**时间**：2026-11-08

**用户请求**

> 参考 Mybase Desktop 和 VNote，创建一个基于 Markdown 文件格式、树形结构分类管理的跨平台知识库管理系统 My_KnowleageBase，使用 Qt 实现，同时提供概要设计和模块级详细设计文档。

**处理与结果**

- 生成完整跨平台 Qt 工程：`src/core` 与 `src/ui` 共 16 个类、约 30 个源文件。
- 编写 `CMakeLists.txt`：Qt 6 优先、兼容 Qt 5.15，Windows 隐藏控制台，macOS 生成 Bundle。
- 编写 `README.md`：三平台构建命令、功能、快捷键、目录结构。
- 编写三份设计文档：`01-overview-design.md`、`02-detailed-design-core.md`、`03-detailed-design-ui.md`。
- 核心能力：任意本地目录作为知识库、树形分类、Markdown 编辑 + 200 ms 防抖实时预览、后台全文搜索、标题大纲、深浅主题、会话恢复。
- 完成跨文件一致性核对：头文件引用、信号槽签名、Qt 5/6 兼容 API、CMake 源列表与文件名对齐。

---

## 阶段 2｜构建环境搭建指南

**时间**：2026-11-08

**用户请求**

> 整理一份面向小白的 Windows 和 Linux 从零开始搭建 Qt 构建系统的详细步骤文档，尽量避免使用体积过大的 Visual Studio，无需在本机实际执行构建，但步骤要完全可用。

**处理与结果**

- 新增独立文档 `04-build-setup-guide.md`。
- Windows 推荐 Qt 官方安装器 + MinGW + CMake + Ninja 组合，完全替代 Visual Studio / MSVC；另提供 MSYS2 UCRT64 免 Qt 账号方案。
- 覆盖 Ubuntu/Debian、Fedora、Arch、openSUSE 的依赖安装命令。
- 补充 Qt 5.15 兼容回退方式、前置检查清单与常见问题排查表。
- 同步更新 `README.md`，移除 Visual Studio 依赖说明。

---

## 阶段 3｜关于纯代码 UI 的说明

**时间**：2026-11-08

**用户请求**

> 项目是否完全通过纯代码实现 UI 而不使用 `.ui` 文件？不使用 `.ui` 文件的原因是什么？

**处理与结果**

- 核查确认：项目无任何 `.ui` 文件，CMake 仅启用 `AUTOMOC`，未启用 `AUTOUIC`。
- 总结纯代码构建 UI 的五点原因：
  1. 界面在运行时动态创建（停靠面板、动态标签页、运行期内容）；
  2. 大量自定义控件；
  3. 需要精确控制主题切换、状态联动与信号槽；
  4. 简化构建链，无需 `uic` 生成中间文件；
  5. 纯代码布局便于版本管理与代码审查。
- 说明代价：无法可视化拖拽，`MainWindow.cpp` 约 800 行。
- 给出后续增量方案：新增设置页、关于页等固定表单时，可在 CMake 开启 `AUTOUIC` 引入 `.ui`，不影响现有架构。

---

## 阶段 4｜qmake 工程与 Release/Debug 双构建

**时间**：2026-11-10

**用户请求**

> 生成带有 release 和 debug 两种构建配置说明的 qmake `.pro` 文件，支持分别编译出两个独立版本。

**处理与结果**

- 创建 `My_KnowleageBase.pro`：Qt 5/Qt 6 通用兼容规则、版本宏、平台特定设置。
- 关闭 `debug_and_release` 双 Makefile 模式，为两种配置分别设置独立的 `DESTDIR`、`OBJECTS_DIR`、`MOC_DIR`，实现产物完全隔离。
- 编写 `05-qmake-build.md`：Windows / Linux 下 Release 与 Debug 的分步构建流程、配置差异、DLL 部署与常见问题。
- 更新 `README.md`，增加 qmake 构建入口。

---

## 阶段 5｜Qt 5.15 以下兼容性修复

**时间**：2026-11-14

**用户请求**

> 修复截图中因 Qt 版本低于 5.15 导致的编译错误，解决 `QFile::moveToTrash` 等高版本 API 的兼容性问题。

用户上传的报错截图：

![KnowledgeBase.cpp 中 moveToTrash 不是 QFile 成员的报错](images/development-history/01-movetotrash-error.png)

**处理与结果**

- 新增跨平台 `movePathToTrash()` 替代 `QFile::moveToTrash`：
  - Windows：`SHFileOperationW`；
  - macOS：移入 `~/.Trash`；
  - Linux：调用 `gio trash`。
- 为 `QTextEdit::setMarkdown`（Qt 5.14 引入）添加版本条件保护，低版本降级为纯文本预览。
- 为 `QPalette::PlaceholderText`（Qt 5.12 引入）添加条件编译。
- 在 CMake 与 `.pro` 中补充 Windows `shell32` 链接配置。
- 文档最低 Qt 版本调整为 5.12+，并说明低版本降级行为。

---

## 阶段 6｜多语言国际化

**时间**：2026-11-14

**用户请求**

> 按 Qt 规范实现多语言支持，覆盖英文、简体中文、繁体中文三种语言，并提供切换与持久化。

**处理与结果**

- 新增 `TranslationManager`：翻译器安装/卸载、语言列表、系统语言解析、多路径 `.qm` 查找。
- 新增 `translations/mkb_en.ts`、`translations/mkb_zh_TW.ts`，各 92 条词条并通过 XML 校验。
- 所有界面字符串改为 `tr()`；`KnowledgeBase` 增加 `Q_DECLARE_TR_FUNCTIONS`。
- 视图菜单动态生成语言项，切换后通过 `changeEvent` 触发 `retranslateUi()` 即时刷新，选择持久化到 `QSettings`。
- 为三个停靠面板补充 `retranslateUi()`，修复搜索面板初始无文字问题。
- CMake 自动调用 `lrelease` 并把 `.qm` 部署到可执行目录；`.pro` 将翻译内嵌进 Qt 资源。
- 新增 `06-i18n.md`，记录新增语言的 7 步流程。
- `.qm` 查找顺序：`exe/translations` → `exe/../translations` → 当前目录 `translations` → `:/i18n`；支持 `MKB_LANG` 环境变量指定启动语言。

---

## 阶段 7｜移植 VNote 的 Markdown 渲染

**时间**：2026-11-14

**用户请求**

> Markdown 文件显示效果很差，请仔细阅读 VNote 的 Markdown 格式解析和显示部分，将该部分功能移植过来，但不需要“自动章节编号”功能。

**处理与结果**

- 新增 `MarkdownRenderer`：以原生 C++ 实现块级/行内 Markdown 解析，输出 Qt 富文本 HTML，行为参考 VNote 使用的 markdown-it / CommonMark。
- 支持：ATX / Setext 标题、引用、嵌套列表、任务列表、GFM 表格、围栏代码块 + 轻量语法高亮、脚注、图片尺寸、`~~删除~~`、`==高亮==`、`^上标^`、`~下标~`。
- `MarkdownPreview` 改用 `setDefaultStyleSheet` + 渲染器 HTML，保留链接路由、滚动位置与相对路径基准。
- `MarkdownUtils` 的标题解析委托给同一渲染器，让大纲与预览共用一套解析逻辑。
- 同步更新 CMake、`.pro`、设计文档与 README，说明支持范围与未支持特性。
- 明确不实现自动章节编号。

---

## 阶段 8｜MinGW 嵌套结构体报错修复

**时间**：2026-11-14

**用户请求**

> 上传编译错误截图，报错为 `constructor required before non-static data member for 'MarkdownRenderer::Options::dark' has been parsed`。

用户上传的报错截图：

![MarkdownRenderer::Options 成员初始化器触发的构造顺序报错](images/development-history/02-mingw-options-error.png)

**处理与结果**

- 定位根因：类内嵌套结构体的默认成员初始化器，与类内默认实参 `= Options()` 组合，触发 MinGW/GCC 的已知解析缺陷——外层类尚未解析完成就要求生成嵌套结构体的默认构造函数。
- 修复方案：把 `toHtml` 拆分为两个重载，移除头文件中的默认实参；在 `.cpp` 中构造默认 `Options`，确保类型完整后再生成构造函数。
- 不改变带 `options` 参数的既有调用逻辑。

---

## 阶段 9｜旧构建缓存导致的连锁报错排查

**时间**：2026-11-14

**用户请求**

> 上传编译错误截图，出现 `null character(s) ignored`、`unterminated #ifdef`、`QFile: No such file or directory` 等报错。

用户上传的报错截图：

![旧构建缓存导致的连锁编译错误](images/development-history/03-stale-build-errors.png)

**处理与结果**

- 逐项核对当前 `MarkdownRenderer.h/.cpp`：文件行数、代码内容、编码完整性。
- 确认当前文件仅 43 行、末尾 `#endif` 完整、纯 UTF-8 无 BOM 无空字节，且全磁盘仅存在一个同名文件。
- 判定报错来自旧构建缓存或未同步的旧文件副本，`qobjectdefs.h` 的级联错误只是前一个头文件预处理失败后的连锁反应。
- 给出 4 步排查方案：文件内容校验 → 工程目录确认 → 完整清理并重新执行 qmake → 收集报错路径信息。

---

## 阶段 10｜预览样式对齐 VNote

**时间**：2026-11-15

**用户请求**

> 上传 VNote 与 My_KnowleageBase 的对比截图，希望把 Markdown 显示效果调得更接近 VNote。

**处理与结果**

- `MarkdownRenderer` 样式改用 `pt` 单位，调整标题、链接、引用、表格，贴近 VNote 排版。
- 代码块改为 VNote 风格的左侧独立行号栏，移除语言标签行，适配深浅主题。
- `MarkdownPreview` 正文字号对齐 VNote 的 11 pt（约 16 px），遍历文档块用 `QTextBlockFormat::setLineHeight` 统一设置 150% 行距。
- 说明 Qt 富文本仅支持 CSS 子集：不支持 `border-radius`、CSS `line-height`、百分比字号继承等，需要用替代方案实现。

---

## 阶段 11｜源码/预览切换与 WebEngine 可选后端

**时间**：2026-11-15

**用户请求**

> 现在效果好一点了，但还是跟 VNote 效果差异较大，可以将 VNote 的显示模块部分源码完全照搬过来吗？另外，希望 Markdown 源文件显示的勾选菜单项，以便实现源文件和预览效果可二选一或同时显示。

补充选择（对话框回答）：**两者并存可切换**。

**处理与结果**

- 新增 `WebPreview`（基于 `QWebEngineView`）：自定义导航策略，处理页内锚点、本地文件请求与外部链接跳转。
- `MarkdownRenderer` 新增 `webStyleSheet()` 提供完整浏览器 CSS，并抽离 `applyThemeColors()` 复用主题色替换。
- `EditorTab` 新增 `PreviewMode` 枚举、`setPreviewMode()`、`isWebPreviewAvailable()`，实现源码/预览控件联动。
- 视图菜单新增“预览引擎”：`内置渲染` / `Chromium 渲染`，全局生效并持久化。
- `AppSettings` 新增 `previewBackend` 配置项。
- CMake 与 `.pro` 条件检测 WebEngine，未安装时自动回退内置渲染。
- 实现“源码 / 预览 / 双栏”三种显示模式。
- 说明 VNote 预览基于 QtWebEngine + markdown-it（JS），无法直接照搬 C++，因此复用现有 C++ 解析结果 + WebEngine 渲染达到等价效果。

---

## 阶段 12｜WebEngine 构建期检测与工具栏显隐

**时间**：2026-11-15

**用户请求**

> 为何是构建时检测 WebEngine 模块，而不是运行时检测呢？另外，菜单栏下的工具栏希望也能显示和隐藏，在菜单视图里增加一个菜单项。

**处理与结果**

- 解释构建期检测原因：
  - WebEngine 是链接期依赖，缺头文件直接编译失败；
  - 运行时缺 DLL 会导致进程启动失败，没有机会执行判断；
  - WebEngine 有必须在 `QApplication` 构造前后设置的初始化属性，配置错误会直接 abort；
  - 代码已有运行期兜底：`EditorTab::isWebPreviewAvailable()`，配置为 Web 但未构建时自动回退。
- 工具栏显隐：取 `QToolBar::toggleViewAction()` 追加到视图菜单，勾选状态与可见性自动同步，并随 `saveState()` / `restoreState()` 持久化。
- 新增 `m_toggleToolBarAction`，同步 `retranslateUi()` 与中英文翻译，更新设计文档动作表。

---

## 阶段 13｜PDF 导出

**时间**：2026-11-15

**用户请求**

> 可以添加导出到 PDF 文件的功能吗？可以选择对一个目录或某个文件输出成 PDF？

补充选择（对话框回答）：目录导出方式 = **合并为一个 PDF（推荐）**。

**处理与结果**

- 新增 `PdfExporter`：
  - `exportFile()`：导出当前笔记（含未保存修改）；
  - `exportMarkdown()`：按 Markdown 内容导出；
  - `exportDirectory()`：递归合并整个目录。
- 复用 `MarkdownRenderer` 生成与预览一致的 HTML，用 `QPdfWriter` 手动分页绘制 A4 PDF。
- 目录导出先生成带目录页的汇总，再逐篇分页输出。
- 重写 `QTextDocument::loadResource` 支持本地图片，为每篇文档设置独立 `baseUrl`，避免子目录相对路径混乱。
- 使用 `QSaveFile` 原子写入，避免失败时留下损坏文件。
- 文件菜单与知识库树右键均增加导出入口，同步翻译、文档与构建配置。

---

## 阶段 14｜标题加粗与应用图标

**时间**：2026-11-15

**用户请求**

> `#`/`##`/`###` 等前缀的文字，可以改为黑体字吗？另外，请生成一个符合知识库含义的图标，并更换应用的图标。

**处理与结果**

- 新增 `MarkdownHighlighter`（`QSyntaxHighlighter`）：源码区标题行整行加粗，通过块状态跟踪跳过围栏代码块。
- `MarkdownEditor` 构造函数挂载高亮器；`MarkdownRenderer` 为预览标题补充内联 `font-weight:bold`。
- 生成知识库主题图标：翻开的书 + 青色书签 + 放大镜，输出多尺寸 PNG 与 Windows ICO。
- 更新 `resources/mkb.qrc` 注册全部尺寸；`main.cpp` 设置多尺寸窗口图标；`resources/win/app.rc` 设置可执行文件图标。
- CMake 开启 `AUTORCC`、`enable_language(RC)`；`.pro` 配置 `RESOURCES` 与 `RC_FILE`。

---

## 阶段 15｜大纲点击同步预览跳转

**时间**：2026-11-15

**用户请求**

> 当显示“大纲”视图时，如果只是显示预览视图，在大纲里点击某一个章节，并不会跳转预览页面的位置，貌似只适用于显示源码视图，这个可以改吗？

**处理与结果**

- `MarkdownHeading` 新增 `anchor` 字段，与预览 HTML 锚点一一对应。
- `MarkdownRenderer::collectHeadingsFrom()` 带出块解析器生成的 `block.anchor`，保证大纲与预览使用同一套锚点规则（含同名标题 `-1` 去重）。
- `EditorTab::goToLine()` 移动编辑器光标后，查找 `heading.line <= line` 的最后一个锚点：
  - WebEngine 走 `m_webPreview->scrollToAnchor()`；
  - 内置预览走 `m_preview->scrollToAnchor()`。
- `WebPreview` 新增 `scrollToAnchor()`，通过 `runJavaScript` 执行 `scrollIntoView()`（转义 `\` 与 `'`）。
- 仅预览、仅源码、双栏三种模式均可用；源码隐藏时后台仍维护光标位置。

---

## 阶段 16｜打开笔记功能

**时间**：2026-11-28

**用户请求**

> 请增加打开笔记的功能，用于弹出对话框选择和打开 Markdown 文件。

**处理与结果**

- 新增“打开笔记...”动作，快捷键 `Ctrl+O`，文件菜单入口。
- 文件对话框支持多选，起始目录优先当前笔记所在目录，无有效路径时回退知识库根目录。
- 增加文件类型校验，非 Markdown 文件弹窗阻止。
- 支持知识库外文件：打开、编辑、预览、导出 PDF。
- 已打开文件再次选择时直接激活对应标签，避免重复创建。
- 扩展会话恢复，外部打开的文件重启后也能恢复。
- 状态栏仅在知识库内显示相对路径，外部文件显示完整路径。
- 已知限制：外部笔记之间的跨文件链接点击暂不打开。

---

## 阶段 17｜工具栏改为纯图标

**时间**：2026-12-05

**用户请求**

> 请将工具栏换成图标。

用户上传的改造前工具栏截图（文字按钮）：

![改造前的文字按钮工具栏：新建笔记、保存、显示源码、显示预览、搜索](images/development-history/04-toolbar-text-buttons.png)

**处理与结果**

- 新增 `ToolBarIcons`：用 `QPainter` 在 24×24 逻辑网格上自绘 5 个线条图标——新建笔记（折角纸张 + 加号）、保存（软盘）、显示源码（`</>`）、显示预览（眼睛）、搜索（放大镜）。
- 按 16/20/24/32/48 尺寸 × DPR 1/2 生成多尺寸 `QIcon`，不依赖 QtSvg 与外部图片资源。
- 工具栏设置 `Qt::ToolButtonIconOnly`，图标 `20×20`。
- 新增 `updateToolBarIcons()`：常态取 `QPalette::ButtonText`，勾选态取 `QPalette::Highlight`；`applyTheme()` 末尾调用，深浅主题切换时自动重绘。
- 菜单与悬停提示仍保留文字；显示源码/显示预览/搜索勾选后图标变为强调色。
- CMake 与 `.pro` 登记新源文件；同步 `03-detailed-design-ui.md` 与 `README.md`。
- 完成括号配对等静态检查；本机无 Qt 工具链，未做实际编译验证。

---

## 阶段 18｜整理开发历史文档

**时间**：2026-12-05

**用户请求**

> 请帮我整理本工程的完整开发历史成 Markdown 和 doc 文件，从最初的请求开始，包括我请求的内容（文字和图片）及你的回复，每次请求作为一个段落，注意格式的美观及图片的显示清晰度。

**处理与结果**

- 汇总项目记忆中的 18 个阶段，按时间顺序整理为本文。
- 将用户上传的原始截图原图复制到 `docs/images/development-history/`，Markdown 与 Word 均按原分辨率嵌入。
- 生成 Markdown：`docs/07-development-history.md`。
- 生成 Word：`docs/07-development-history.docx`，包含标题层级、请求引用块、结果要点、图片题注与页码。
- 后续新增功能时，可在本文末尾继续追加阶段。

---

## 结语与技术要点

- **双构建系统**：新增源文件必须同时登记到 `CMakeLists.txt` 与 `My_KnowleageBase.pro`，否则 qmake 构建会链接失败。
- **跨平台兼容**：Qt 5.12+ 为目标下限，高版本 API 需条件编译或等价替代（如回收站、`setMarkdown`、`PlaceholderText`）。
- **Markdown 能力**：解析、渲染、大纲、PDF 共用 `MarkdownRenderer`，避免多套解析逻辑产生差异。
- **GCC 兼容**：避免“嵌套结构体默认成员初始化器 + 类内默认实参”的组合，改用重载拆分。
- **构建缓存**：出现离奇的行号/空字符报错时，先清缓存、重跑 qmake，再检查源码。
- **弱依赖设计**：WebEngine 为可选构建项，未安装时保持内置渲染可用；工具栏图标运行期自绘，避免额外资源依赖。
- **验证现状**：除文档整理外，全部改动均未经本机实际编译；需在具备 Qt 工具链的环境完成最终构建验证。
