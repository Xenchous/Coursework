#ifndef PLAYERCONTROLLER_H
#define PLAYERCONTROLLER_H

#include <QObject>
#include <QKeyEvent>
#include <QVector>

#include "player.h"
#include "constants.h"

class PlayerController : public QObject
{
    Q_OBJECT

public:

    explicit PlayerController(
        Player* player,
        const QVector<QVector<int>>* map,
        QObject* parent = nullptr
        );

    void handleKeyPress(QKeyEvent* event);
    void handleKeyRelease(QKeyEvent* event);

    void updatePosition();

private:

    bool checkCollision(
        qreal x,
        qreal y
        ) const;

    bool isSolidTile(
        int row,
        int column
        ) const;

    bool isGroundBelow(
        qreal x,
        qreal y
        ) const;

    void checkTileTriggers(
        qreal x,
        qreal y
        );

    Player* m_player;

    const QVector<QVector<int>>* m_map;

    bool m_leftPressed;
    bool m_rightPressed;

    //падение

    bool m_isFalling;

    qreal m_fallStartY;
};

#endif