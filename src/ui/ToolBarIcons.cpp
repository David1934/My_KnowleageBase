#include "ui/ToolBarIcons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QRectF>

#include <functional>

namespace {

constexpr qreal kGrid = 24.0;

void preparePainter(QPainter &painter, const QColor &color)
{
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color);
    pen.setWidthF(1.8);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
}

void addPixmaps(QIcon &icon, const std::function<void(QPainter &)> &draw,
                const QColor &color, QIcon::State state)
{
    const int sizes[] = {16, 20, 24, 32, 48};
    for (int size : sizes) {
        for (int ratio = 1; ratio <= 2; ++ratio) {
            QPixmap pixmap(size * ratio, size * ratio);
            pixmap.fill(Qt::transparent);

            QPainter painter(&pixmap);
            painter.scale(size * ratio / kGrid, size * ratio / kGrid);
            preparePainter(painter, color);
            draw(painter);
            painter.end();

            pixmap.setDevicePixelRatio(ratio);
            icon.addPixmap(pixmap, QIcon::Normal, state);
            icon.addPixmap(pixmap, QIcon::Active, state);
        }
    }
}

QIcon renderIcon(const std::function<void(QPainter &)> &draw,
                 const QColor &normal, const QColor &accent)
{
    QIcon icon;
    addPixmaps(icon, draw, normal, QIcon::Off);
    addPixmaps(icon, draw, accent, QIcon::On); // 勾选态（可切换动作）
    return icon;
}

// 新建笔记：带折角的纸张 + 加号
void drawNewNote(QPainter &painter)
{
    QPainterPath page;
    page.moveTo(6, 2.5);
    page.lineTo(14.5, 2.5);
    page.lineTo(19, 7);
    page.lineTo(19, 21.5);
    page.lineTo(6, 21.5);
    page.closeSubpath();
    painter.drawPath(page);

    painter.drawLine(QPointF(14.5, 2.5), QPointF(14.5, 7));
    painter.drawLine(QPointF(14.5, 7), QPointF(19, 7));

    painter.drawLine(QPointF(9.5, 16), QPointF(15.5, 16));
    painter.drawLine(QPointF(12.5, 13), QPointF(12.5, 19));
}

// 保存：软盘
void drawSave(QPainter &painter)
{
    painter.drawRoundedRect(QRectF(3.5, 3.5, 17, 17), 2, 2);
    painter.drawRect(QRectF(7.5, 3.5, 8, 5.5));
    painter.drawRoundedRect(QRectF(7, 13.5, 10, 7), 1, 1);
    painter.drawLine(QPointF(9, 16.5), QPointF(15, 16.5));
}

// 显示源码：</>
void drawToggleSource(QPainter &painter)
{
    QPainterPath left;
    left.moveTo(9, 7.5);
    left.lineTo(3.5, 12);
    left.lineTo(9, 16.5);
    painter.drawPath(left);

    QPainterPath right;
    right.moveTo(15, 7.5);
    right.lineTo(20.5, 12);
    right.lineTo(15, 16.5);
    painter.drawPath(right);
}

// 显示预览：眼睛
void drawTogglePreview(QPainter &painter)
{
    QPainterPath eye;
    eye.moveTo(2.5, 12);
    eye.cubicTo(6, 6.5, 18, 6.5, 21.5, 12);
    eye.cubicTo(18, 17.5, 6, 17.5, 2.5, 12);
    painter.drawPath(eye);
    painter.drawEllipse(QPointF(12, 12), 2.8, 2.8);
}

// 搜索：放大镜
void drawSearch(QPainter &painter)
{
    painter.drawEllipse(QPointF(10.5, 10.5), 6.2, 6.2);
    painter.drawLine(QPointF(15.1, 15.1), QPointF(20.5, 20.5));
}

} // namespace

QIcon ToolBarIcons::newNote(const QColor &normal, const QColor &accent)
{
    return renderIcon(drawNewNote, normal, accent);
}

QIcon ToolBarIcons::save(const QColor &normal, const QColor &accent)
{
    return renderIcon(drawSave, normal, accent);
}

QIcon ToolBarIcons::toggleSource(const QColor &normal, const QColor &accent)
{
    return renderIcon(drawToggleSource, normal, accent);
}

QIcon ToolBarIcons::togglePreview(const QColor &normal, const QColor &accent)
{
    return renderIcon(drawTogglePreview, normal, accent);
}

QIcon ToolBarIcons::search(const QColor &normal, const QColor &accent)
{
    return renderIcon(drawSearch, normal, accent);
}
