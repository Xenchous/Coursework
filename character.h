#ifndef CHARACTER_H
#define CHARACTER_H

#include <QPointF>
#include <QRectF>

class Character {
public:
    Character(qreal startX, qreal startY);
    virtual ~Character() = default;

    QPointF getPosition() const;
    void setPosition(qreal x, qreal y);
    void setPosition(const QPointF& pos);

    QRectF getBoundingBox() const;

protected:
    QPointF m_position;
    qreal m_width;
    qreal m_height;
};

#endif