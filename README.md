# My_KnowleageBase

基于 Markdown 文件与目录树的知识库管理工具，使用 C++17 + Qt Widgets 实现，一套源码可在 Windows / Linux / macOS 编译。

设计参考 Mybase Desktop 的树形分类与 VNote 的纯 Markdown 存储理念：**文件系统即数据库**，目录是分类，`.md` 文件是笔记，不引入专有格式。

## 功能

- 打开任意本地目录作为知识库，目录树展示分类与笔记
- 新建笔记 / 新建文件夹 / 重命名 / 移入回收站删除
- Markdown 编辑 + 实时预览（200 ms 防抖）
- 自研 Markdown 渲染（参考 VNote 的解析与排版）：ATX/Setext 标题、引用、嵌套列表、任务列表、GFM 表格、围栏代码块 + 轻量语法高亮、脚注、图片尺寸、`~~删除~~`/`==高亮==`/`^上标^`/`~下标~`、标题锚点、深浅主题 CSS
- 可选 Chromium 预览后端：构建环境安装 QtWebEngine 时，可在「视图 → 预览引擎」切换到 `Chromium 渲染`，获得更接近 VNote 的排版；未安装时自动使用内置 `QTextBrowser`
- 视图菜单可勾选「显示源码」「显示预览」，支持源码、预览或双栏三种模式
- 主工具栏为纯图标显示（新建 / 保存 / 显示源码 / 显示预览 / 搜索），图标随主题重绘，勾选态以强调色区分
- 行号、当前行高亮、跳转到指定行
- 知识库全文搜索（后台线程、大小写选项、结果跳转）
- 导出 PDF：单篇笔记导出，或把整个目录递归合并为一个带目录页的 PDF（A4 分页、图片随文档嵌入）
- 打开笔记：文件对话框多选 Markdown，可打开知识库之外的独立文件，会话退出后仍会恢复
- 源码区语法提示：`#`～`######` 标题行加粗；应用图标（书 + 书签 + 放大镜）随窗口与可执行文件生效
- 根据标题自动生成大纲并导航
- 深浅主题、编辑器字号缩放
- 多语言支持（English / 简体中文 / 繁體中文），运行时切换
- 会话恢复：上次知识库、打开的标签页、窗口布局

## 环境要求

- CMake ≥ 3.16
- C++17 编译器（MinGW GCC 9+ / MSVC 2019+ / Clang 10+）
- Qt 6.x 或 Qt 5.12+（Widgets、Concurrent 模块；建议 5.15+）
- Qt LinguistTools（可选，用于把 `translations/*.ts` 自动编译为 `.qm`）

## 构建

> 从零准备 Windows / Linux 构建环境的详细步骤见
> [docs/04-build-setup-guide.md](docs/04-build-setup-guide.md)（Windows 使用 MinGW，无需 Visual Studio）。

### Windows（MinGW + Qt6 + Ninja）

在开始菜单打开 Qt 的 MinGW 命令行（如 “Qt 6.8.1 (MinGW 13.1.0 64-bit）”），执行：

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.1\mingw_64
cmake --build build
```

产物：`build\My_KnowleageBase.exe`

### Linux

```bash
sudo apt install -y build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools libgl1-mesa-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

产物：`build/My_KnowleageBase`

### macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build -j
```

产物：`build/My_KnowleageBase.app`

### qmake（可选，Release / Debug 双版本）

项目同时提供 `My_KnowleageBase.pro`，可分别产出 `bin/release` 与 `bin/debug` 两个版本，详细步骤见
[docs/05-qmake-build.md](docs/05-qmake-build.md)。

### 多语言

英文与繁体中文的翻译位于 `translations/`。CMake 找到 `Qt::lrelease` 或 qmake 启用
`lrelease embed_translations` 时会自动生成 `.qm`；否则可手动运行 `lrelease`。
新增语言的完整步骤见 [docs/06-i18n.md](docs/06-i18n.md)。

## 快捷键

| 操作 | 快捷键 |
| --- | --- |
| 打开知识库 | `Ctrl+Shift+O` |
| 新建笔记 | `Ctrl+N` |
| 新建文件夹 | `Ctrl+Shift+N` |
| 保存 / 全部保存 | `Ctrl+S` / `Ctrl+Shift+S` |
| 显示/隐藏预览 | `Ctrl+P` |
| 显示/隐藏知识库树 | `Ctrl+B` |
| 显示/隐藏大纲 | `Ctrl+Alt+O` |
| 搜索 | `Ctrl+Shift+F` |
| 放大 / 缩小 / 重置字号 | `Ctrl++` / `Ctrl+-` / `Ctrl+0` |
| 退出 | `Ctrl+Q` |

## 目录结构

```text
My_KnowleageBase/
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── 01-overview-design.md
│   ├── 02-detailed-design-core.md
│   ├── 03-detailed-design-ui.md
│   ├── 04-build-setup-guide.md
│   ├── 05-qmake-build.md
│   └── 06-i18n.md
├── translations/
│   ├── mkb_en.ts
│   └── mkb_zh_TW.ts
└── src/
    ├── main.cpp
    ├── core/      # 知识库、Markdown 工具、搜索、配置
    └── ui/        # 主窗口、树、编辑器、预览、大纲、搜索面板
```

## 数据约定

- 知识库根目录即用户选择的任意本地目录
- 笔记扩展名：`.md`、`.markdown`、`.mdown`、`.mkd`
- 文本统一 UTF-8，保存使用 `QSaveFile` 原子写入
- 隐藏文件与隐藏目录不在树中显示；非 Markdown 文件保留但默认不显示
- 删除默认移入系统回收站
- 应用配置由 `QSettings` 保存，不写入知识库目录

## 已知限制

- 预览使用自研 `MarkdownRenderer` 生成 Qt 富文本 HTML，暂不支持数学公式、Mermaid/PlantUML、可交互复选框与完整 HTML 块
- 标题只生成锚点用于跳转，不提供自动章节编号
- 不监听已打开文件的外部修改
- 搜索无索引，超大知识库速度受限；单文件上限 5 MB，结果上限 1000
- 不支持在树中拖拽移动文件

详细设计见 `docs/` 目录；完整开发历程见 [docs/07-development-history.md](docs/07-development-history.md)（同目录提供 `.docx` 版本）。
