#-------------------------------------------------
# My_KnowleageBase qmake 工程文件
#
# 与 CMakeLists.txt 使用同一套源码。
# 默认采用“影子构建”，分别生成 Release / Debug 两个版本：
#   Release -> bin/release/My_KnowleageBase(.exe)
#   Debug   -> bin/debug/My_KnowleageBase(.exe)
#
# 构建命令见 docs/05-qmake-build.md
#-------------------------------------------------

TEMPLATE = app
TARGET = My_KnowleageBase
VERSION = 0.1.0

QT += core gui widgets concurrent

CONFIG += c++17

# 关闭 debug_and_release 双 Makefile 模式，
# 由命令行 CONFIG+=release / CONFIG+=debug 决定单次构建类型。
CONFIG -= debug_and_release

# Windows：GUI 子系统，运行时不弹出控制台窗口
win32: CONFIG += windows

# Qt < 5.15 的 Windows 回收站兜底使用 SHFileOperationW
win32-g++: LIBS += -lshell32
win32-msvc*: LIBS += shell32.lib

# macOS：生成 .app 应用包
macx: CONFIG += app_bundle

# 头文件搜索根目录（源码中使用 core/...、ui/... 形式引用）
INCLUDEPATH += $$PWD/src

# 版本号宏，与 CMake 中的 MKB_VERSION 保持一致
DEFINES += MKB_VERSION=\\\"$$VERSION\\\"

# 开发期翻译文件目录，运行时优先从这里加载 .qm
DEFINES += MKB_TRANSLATIONS_DIR=\\\"$$PWD/translations\\\"

# 多语言：构建时自动运行 lrelease，并将 .qm 嵌入资源（:/i18n）
CONFIG += lrelease embed_translations
TRANSLATIONS += \
    translations/mkb_en.ts \
    translations/mkb_zh_TW.ts

# MSVC 下强制源码与执行字符集为 UTF-8（本项目默认使用 MinGW，此项为兼容保留）
msvc: QMAKE_CXXFLAGS += /utf-8

# 非 MSVC 编译器打开常用警告
!msvc: QMAKE_CXXFLAGS += -Wall -Wextra

#-------------------------------------------------
# 头文件（含 Q_OBJECT 的类必须列入，qmake 才会调用 moc）
#-------------------------------------------------
HEADERS += \
    src/core/AppSettings.h \
    src/core/KnowledgeBase.h \
    src/core/MarkdownUtils.h \
    src/core/MarkdownRenderer.h \
    src/core/PdfExporter.h \
    src/core/SearchService.h \
    src/core/TranslationManager.h \
    src/ui/MainWindow.h \
    src/ui/FileTreeDock.h \
    src/ui/MarkdownFilterProxyModel.h \
    src/ui/EditorTab.h \
    src/ui/MarkdownEditor.h \
    src/ui/MarkdownHighlighter.h \
    src/ui/MarkdownPreview.h \
    src/ui/OutlineDock.h \
    src/ui/SearchDock.h \
    src/ui/ToolBarIcons.h

#-------------------------------------------------
# 源文件
#-------------------------------------------------
SOURCES += \
    src/main.cpp \
    src/core/AppSettings.cpp \
    src/core/KnowledgeBase.cpp \
    src/core/MarkdownUtils.cpp \
    src/core/MarkdownRenderer.cpp \
    src/core/PdfExporter.cpp \
    src/core/SearchService.cpp \
    src/core/TranslationManager.cpp \
    src/ui/MainWindow.cpp \
    src/ui/FileTreeDock.cpp \
    src/ui/MarkdownFilterProxyModel.cpp \
    src/ui/EditorTab.cpp \
    src/ui/MarkdownEditor.cpp \
    src/ui/MarkdownHighlighter.cpp \
    src/ui/MarkdownPreview.cpp \
    src/ui/OutlineDock.cpp \
    src/ui/SearchDock.cpp \
    src/ui/ToolBarIcons.cpp

# 应用图标：窗口图标（多尺寸 PNG）与 Windows 可执行文件图标
RESOURCES += resources/mkb.qrc
win32: RC_FILE = resources/win/app.rc

#-------------------------------------------------
# 可选：QtWebEngine 预览后端
#
# 安装并配置了 webenginewidgets 模块时启用“Chromium 渲染”；
# 否则仅使用内置 QTextBrowser 预览。
#-------------------------------------------------
qtHaveModule(webenginewidgets) {
    message("My_KnowleageBase: WebEngine preview enabled")
    QT += webenginewidgets
    DEFINES += MKB_HAS_WEBENGINE
    HEADERS += src/ui/WebPreview.h
    SOURCES += src/ui/WebPreview.cpp
} else {
    message("My_KnowleageBase: WebEngine preview disabled")
}

#-------------------------------------------------
# Debug / Release 输出目录隔离
#
# 两个版本使用不同的目标目录与中间文件目录，
# 因此可以同时存在，互不覆盖。
#-------------------------------------------------
CONFIG(debug, debug|release) {
    message("My_KnowleageBase: Debug build")
    DESTDIR     = $$PWD/bin/debug
    OBJECTS_DIR = $$OUT_PWD/obj/debug
    MOC_DIR     = $$OUT_PWD/moc/debug
} else {
    message("My_KnowleageBase: Release build")
    DESTDIR     = $$PWD/bin/release
    OBJECTS_DIR = $$OUT_PWD/obj/release
    MOC_DIR     = $$OUT_PWD/moc/release
}
