#ifndef TOOLBARICONS_H
#define TOOLBARICONS_H

#include <QColor>
#include <QIcon>

// 工具栏图标：用 QPainter 在 24x24 网格上绘制单色线条图标，
// 颜色取自当前调色板，因此浅色/深色主题下都清晰，且不依赖 QtSvg 或外部资源。
namespace ToolBarIcons {

QIcon newNote(const QColor &normal, const QColor &accent);
QIcon save(const QColor &normal, const QColor &accent);
QIcon toggleSource(const QColor &normal, const QColor &accent);
QIcon togglePreview(const QColor &normal, const QColor &accent);
QIcon search(const QColor &normal, const QColor &accent);

} // namespace ToolBarIcons

#endif // TOOLBARICONS_H
