#pragma once
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QPainterPath>

namespace Launcher::Multiplayer
{
    // Self-contained vector emblem, independent of working directory or
    // external image files. Generate both standard and high-DPI icon sizes.
    inline QIcon omwmpIcon()
    {
        QIcon icon;
        for (const int size : {16, 24, 32, 48, 64, 128, 256})
        {
            QPixmap image(size, size);
            image.fill(Qt::transparent);
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            p.scale(size / 64.0, size / 64.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#161d27"));
            p.drawRoundedRect(QRectF(1, 1, 62, 62), 13, 13);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#dcb477"), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawEllipse(QRectF(13, 13, 38, 38));
            p.drawLine(QPointF(19, 39), QPointF(32, 23));
            p.drawLine(QPointF(32, 23), QPointF(45, 39));
            p.drawLine(QPointF(19, 39), QPointF(45, 39));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#f4e3c2"));
            for (const auto point : {QPointF(19,39), QPointF(32,23), QPointF(45,39)})
                p.drawEllipse(point, 3.4, 3.4);
            p.end();
            icon.addPixmap(image);
        }
        return icon;
    }
}
