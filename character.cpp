#include "character.h"
#include "constants.h"

Character::Character(qreal startX, qreal startY)
    : m_position(startX, startY), m_width(Constants::TILE_SIZE), m_height(Constants::TILE_SIZE) {}

QPointF Character::getPosition() const {
    return m_position;
}

void Character::setPosition(qreal x, qreal y) {
    m_position.setX(x);
    m_position.setY(y);
}

void Character::setPosition(const QPointF& pos) {
    m_position = pos;
}

QRectF Character::getBoundingBox() const {
    return QRectF(m_position.x(), m_position.y(), m_width, m_height);
}