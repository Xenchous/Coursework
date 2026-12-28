#ifndef PLAYER_H
#define PLAYER_H

#include <QPointF>

class Player
{
public:
    Player(qreal startX, qreal startY);
    ~Player() = default;

    //позиция
    QPointF getPosition() const;
    void setPosition(qreal x, qreal y);
    void setPosition(const QPointF& position);

    //скорость
    qreal getVelocityX() const;
    void setVelocityX(qreal vx);

    qreal getVelocityY() const;
    void setVelocityY(qreal vy);

    //скорость горизонтального движения
    qreal getSpeed() const;
    void setSpeed(qreal speed);

    //прыжок
    void jump();

    //здоровье
    int getHp() const;
    void setHp(int hp);

    void takeDamage(int amount);
    void heal(int amount);

    //состояние нахождения на земле
    bool isGrounded() const;
    void setGrounded(bool grounded);

private:
    QPointF m_position;

    qreal m_vx;
    qreal m_vy;

    qreal m_speed;
    qreal m_jumpStrength;

    int m_hp;
    int m_maxHp;

    bool m_grounded;
};

#endif