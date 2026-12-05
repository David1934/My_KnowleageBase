cmake_minimum_required(VERSION 3.16)

project(My_KnowleageBase VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Qt6 优先，找不到时回退 Qt5（官方兼容写法）
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Concurrent)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Concurrent)

set(APP_SOURCES
    src/main.cpp

    src/core/AppSettings.h
    src/core/AppSettings.cpp
    src/core/KnowledgeBase.h
    src/core/KnowledgeBase.cpp
    src/core/MarkdownUtils.h
    src/core/MarkdownUtils.cpp
    src/core/MarkdownRenderer.h
    src/core/MarkdownRenderer.cpp
    src/core/PdfExporter.h
    src/core/PdfExporter.cpp
    src/core/SearchService.h
    src/core/SearchService.cpp
    src/core/TranslationManager.h
    src/core/TranslationManager.cpp

    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/FileTreeDock.h
    src/ui/FileTreeDock.cpp
    src/ui/MarkdownFilterProxyModel.h
    src/ui/MarkdownFilterProxyModel.cpp
    src/ui/EditorTab.h
    src/ui/EditorTab.cpp
    src/ui/MarkdownEditor.h
    src/ui/MarkdownEditor.cpp
    src/ui/MarkdownHighlighter.h
    src/ui/MarkdownHighlighter.cpp
    src/ui/MarkdownPreview.h
    src/ui/MarkdownPreview.cpp
    src/ui/OutlineDock.h
    src/ui/OutlineDock.cpp
    src/ui/SearchDock.h
    src/ui/SearchDock.cpp
    src/ui/ToolBarIcons.h
    src/ui/ToolBarIcons.cpp

    resources/mkb.qrc
)

add_executable(My_KnowleageBase ${APP_SOURCES})

target_include_directories(My_KnowleageBase PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(My_KnowleageBase PRIVATE
    MKB_VERSION="${PROJECT_VERSION}"
    MKB_TRANSLATIONS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/translations"
)

target_link_libraries(My_KnowleageBase PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Concurrent
)

# Qt < 5.15 的 Windows 回收站兜底使用 SHFileOperationW
if(WIN32)
    target_link_libraries(My_KnowleageBase PRIVATE shell32)

    # Windows 可执行文件图标（.exe 在资源管理器中的显示图标）
    enable_language(RC)
    target_sources(My_KnowleageBase PRIVATE resources/win/app.rc)
endif()

#-------------------------------------------------
# 可选：QtWebEngine 预览后端
#
# 找到 WebEngineWidgets 时启用“Chromium 渲染”预览；
# 未安装该模块时仍使用内置 QTextBrowser 预览。
#-------------------------------------------------
find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS WebEngineWidgets)
if(TARGET Qt${QT_VERSION_MAJOR}::WebEngineWidgets)
    target_sources(My_KnowleageBase PRIVATE
        src/ui/WebPreview.h
        src/ui/WebPreview.cpp
    )
    target_link_libraries(My_KnowleageBase PRIVATE Qt${QT_VERSION_MAJOR}::WebEngineWidgets)
    target_compile_definitions(My_KnowleageBase PRIVATE MKB_HAS_WEBENGINE)
    message(STATUS "WebEngineWidgets found: web preview enabled")
else()
    message(STATUS "WebEngineWidgets not found: web preview disabled")
endif()

set_target_properties(My_KnowleageBase PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "My_KnowleageBase"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.example.My_KnowleageBase"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

if(MSVC)
    target_compile_options(My_KnowleageBase PRIVATE /utf-8 /W3)
else()
    target_compile_options(My_KnowleageBase PRIVATE -Wall -Wextra)
endif()

include(GNUInstallDirs)
install(TARGETS My_KnowleageBase
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

#-------------------------------------------------
# 多语言：.ts -> .qm
#
# LinguistTools 是可选依赖。找到 lrelease 时自动生成 .qm
# 并复制到可执行文件目录；找不到时跳过，程序仍可使用源码中的
# 简体中文，运行 lrelease 后即可启用英文 / 繁体中文。
#-------------------------------------------------
set(MKB_TS_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/translations/mkb_en.ts
    ${CMAKE_CURRENT_SOURCE_DIR}/translations/mkb_zh_TW.ts
)

find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS LinguistTools)
if(TARGET Qt${QT_VERSION_MAJOR}::lrelease)
    set(MKB_QM_FILES)
    foreach(ts_file IN LISTS MKB_TS_FILES)
        get_filename_component(ts_name "${ts_file}" NAME_WE)
        set(qm_file "${CMAKE_CURRENT_BINARY_DIR}/translations/${ts_name}.qm")
        add_custom_command(
            OUTPUT "${qm_file}"
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    "${CMAKE_CURRENT_BINARY_DIR}/translations"
            COMMAND $<TARGET_FILE:Qt${QT_VERSION_MAJOR}::lrelease>
                    "${ts_file}" -qm "${qm_file}"
            DEPENDS "${ts_file}"
            COMMENT "lrelease ${ts_name}.ts"
            VERBATIM)
        list(APPEND MKB_QM_FILES "${qm_file}")
    endforeach()

    add_custom_target(mkb_translations ALL DEPENDS ${MKB_QM_FILES})
    add_dependencies(My_KnowleageBase mkb_translations)

    add_custom_command(TARGET My_KnowleageBase POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
                "$<TARGET_FILE_DIR:My_KnowleageBase>/translations"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${MKB_QM_FILES}
                "$<TARGET_FILE_DIR:My_KnowleageBase>/translations"
        VERBATIM)

    install(FILES ${MKB_QM_FILES}
        DESTINATION ${CMAKE_INSTALL_BINDIR}/translations)
else()
    message(STATUS "LinguistTools not found: .qm files will not be generated")
endif()
