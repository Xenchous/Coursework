#include "player.h"

#include <algorithm>

Player::Player(qreal startX, qreal startY)
    : m_position(startX, startY),
    m_vx(0.0),
    m_vy(0.0),
    m_speed(4.0),
    m_jumpStrength(-10.0),
    m_hp(100),
    m_maxHp(100),
    m_grounded(false)
{
}

QPointF Player::getPosition() const
{
    return m_position;
}

void Player::setPosition(qreal x, qreal y)
{
    m_position.setX(x);
    m_position.setY(y);
}

void Player::setPosition(const QPointF& position)
{
    m_position = position;
}

qreal Player::getVelocityX() const
{
    return m_vx;
}

void Player::setVelocityX(qreal vx)
{
    m_vx = vx;
}

qreal Player::getVelocityY() const
{
    return m_vy;
}

void Player::setVelocityY(qreal vy)
{
    m_vy = vy;
}

qreal Player::getSpeed() const
{
    return m_speed;
}

void Player::setSpeed(qreal speed)
{
    m_speed = speed;
}

void Player::jump()
{
    if (m_grounded)
    {
        m_vy = m_jumpStrength;
        m_grounded = false;
    }
}

int Player::getHp() const
{
    return m_hp;
}

void Player::setHp(int hp)
{
    m_hp = std::clamp(hp, 0, m_maxHp);
}

void Player::takeDamage(int amount)
{
    if (amount <= 0)
        return;

    m_hp = std::max(0, m_hp - amount);
}

void Player::heal(int amount)
{
    if (amount <= 0)
        return;

    m_hp = std::min(m_maxHp, m_hp + amount);
}

bool Player::isGrounded() const
{
    return m_grounded;
}

void Player::setGrounded(bool grounded)
{
    m_grounded = grounded;
}