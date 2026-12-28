#include "play_music.h"
#include "playercontroller.h"

#include <cmath>
#include <algorithm>

PlayerController::PlayerController(
    Player* player,
    const QVector<QVector<int>>* map,
    QObject* parent
    )
    : QObject(parent),
    m_player(player),
    m_map(map),
    m_leftPressed(false),
    m_rightPressed(false),
    m_isFalling(false),
    m_fallStartY(0.0)
{
}


void PlayerController::handleKeyPress(
    QKeyEvent* event
    )
{
    if (!event)
        return;

    switch (event->key())
    {
    case Qt::Key_A:
    case Qt::Key_Left:

        m_leftPressed = true;
        break;

    case Qt::Key_D:
    case Qt::Key_Right:

        m_rightPressed = true;
        break;

    case Qt::Key_W:
    case Qt::Key_Up:
    case Qt::Key_Space:

        if (
            m_player &&
            m_player->isGrounded()
            )
        {
            m_player->jump();

            //прыжок тоже считается началом
            //потенциального падения.
            m_isFalling = true;

            m_fallStartY =
                m_player->getPosition().y();
        }

        break;

    default:
        break;
    }
}

void PlayerController::handleKeyRelease(
    QKeyEvent* event
    )
{
    if (!event)
        return;

    switch (event->key())
    {
    case Qt::Key_A:
    case Qt::Key_Left:

        m_leftPressed = false;
        break;

    case Qt::Key_D:
    case Qt::Key_Right:

        m_rightPressed = false;
        break;

    default:
        break;
    }
}

void PlayerController::updatePosition()
{
    if (
        !m_player ||
        !m_map ||
        m_map->isEmpty()
        )
    {
        return;
    }

    const qreal tileSize =
        Constants::TILE_SIZE;

    QPointF pos =
        m_player->getPosition();

    //движение по X

    qreal dx = 0.0;

    if (m_leftPressed)
        dx -= m_player->getSpeed();

    if (m_rightPressed)
        dx += m_player->getSpeed();

    if (dx != 0.0)
    {
        qreal newX =
            pos.x() + dx;

        if (
            !checkCollision(
                newX,
                pos.y()
                )
            )
        {
            pos.setX(newX);
        }
        else
        {
            if (dx > 0.0)
            {
                int column =
                    static_cast<int>(
                        std::floor(
                            (
                                newX +
                                tileSize -
                                0.001
                                ) /
                            tileSize
                            )
                        );

                pos.setX(
                    column * tileSize -
                    tileSize
                    );
            }
            else
            {
                int column =
                    static_cast<int>(
                        std::floor(
                            newX /
                            tileSize
                            )
                        );

                pos.setX(
                    (column + 1) *
                    tileSize
                    );
            }
        }
    }

    //проверка земли

    if (m_player->isGrounded())
    {
        if (
            isGroundBelow(
                pos.x(),
                pos.y()
                )
            )
        {
            m_player->setVelocityY(0.0);

            m_player->setPosition(pos);

            checkTileTriggers(
                pos.x(),
                pos.y()
                );

            return;
        }

        //игрок ушёл с края платформы
        m_player->setGrounded(false);

        if (!m_isFalling)
        {
            m_isFalling = true;

            m_fallStartY =
                pos.y();
        }
    }

    //гравитация

    qreal vy =
        m_player->getVelocityY();

    vy += 0.5;

    if (vy > 12.0)
        vy = 12.0;

    m_player->setVelocityY(vy);

    //начало падения

    if (
        !m_isFalling &&
        vy > 0.0
        )
    {
        m_isFalling = true;

        m_fallStartY =
            pos.y();
    }

    //движение по Y

    qreal newY =
        pos.y() + vy;

    //вверх

    if (vy < 0.0)
    {
        if (
            !checkCollision(
                pos.x(),
                newY
                )
            )
        {
            pos.setY(newY);
        }
        else
        {
            int row =
                static_cast<int>(
                    std::floor(
                        newY /
                        tileSize
                        )
                    );

            pos.setY(
                (row + 1) *
                tileSize
                );

            m_player->setVelocityY(0.0);
        }

        m_player->setGrounded(false);
    }

    //падение вниз

    else if (vy > 0.0)
    {
        if (
            !checkCollision(
                pos.x(),
                newY
                )
            )
        {
            pos.setY(newY);

            m_player->setGrounded(false);
        }
        else
        {
            //приземление

            int row =
                static_cast<int>(
                    std::floor(
                        (
                            newY +
                            tileSize
                            ) /
                        tileSize
                        )
                    );

            pos.setY(
                row * tileSize -
                tileSize
                );

            m_player->setVelocityY(0.0);

            m_player->setGrounded(true);

            //урон от падения

            if (m_isFalling)
            {
                qreal fallDistance =
                    pos.y() -
                    m_fallStartY;

                //на случай падения на более высокую
                // поверхность
                if (fallDistance < 0.0)
                    fallDistance = 0.0;

                qreal fallBlocks =
                    fallDistance /
                    tileSize;

                // 10 блоков = 20 HP
                // 15 блоков = 40 HP
                // 20 блоков = 60 HP
                // 25 блоков = 80 HP

                if (
                    fallBlocks >= 10.0
                    )
                {
                    int damageBars =
                        1 +
                        static_cast<int>(
                            std::floor(
                                (
                                    fallBlocks -
                                    10.0
                                    ) /
                                5.0
                                )
                            );

                    int damage =
                        damageBars * 20;

                    m_player->takeDamage(
                        damage
                        );

                    playSfx(PlayMusic::Sound::FallImpact);
                }

                m_isFalling = false;
            }
        }
    }


    else
    {
        if (
            isGroundBelow(
                pos.x(),
                pos.y()
                )
            )
        {
            m_player->setGrounded(true);
            m_player->setVelocityY(0.0);
        }
        else
        {
            m_player->setGrounded(false);

            if (!m_isFalling)
            {
                m_isFalling = true;

                m_fallStartY =
                    pos.y();
            }
        }
    }

    //сохранение позиции

    m_player->setPosition(pos);

    checkTileTriggers(
        pos.x(),
        pos.y()
        );
}

bool PlayerController::isSolidTile(
    int row,
    int column
    ) const
{
    if (
        !m_map ||
        m_map->isEmpty()
        )
    {
        return true;
    }

    int height =
        m_map->size();

    int width =
        (*m_map)[0].size();

    if (
        row < 0 ||
        row >= height ||
        column < 0 ||
        column >= width
        )
    {
        return true;
    }

    int tile =
        (*m_map)[row][column];

    return
        tile ==
            Constants::TILE_WALL ||
        tile ==
            Constants::TILE_BLUE_BLOCK;
}

//коллизия

bool PlayerController::checkCollision(
    qreal x,
    qreal y
    ) const
{
    if (
        !m_map ||
        m_map->isEmpty()
        )
    {
        return false;
    }

    const qreal tileSize =
        Constants::TILE_SIZE;

    QRectF playerRect(
        x + 3.0,
        y + 2.0,
        tileSize - 6.0,
        tileSize - 3.0
        );

    int startColumn =
        static_cast<int>(
            std::floor(
                playerRect.left() /
                tileSize
                )
            );

    int endColumn =
        static_cast<int>(
            std::floor(
                (
                    playerRect.right() -
                    0.001
                    ) /
                tileSize
                )
            );

    int startRow =
        static_cast<int>(
            std::floor(
                playerRect.top() /
                tileSize
                )
            );

    int endRow =
        static_cast<int>(
            std::floor(
                (
                    playerRect.bottom() -
                    0.001
                    ) /
                tileSize
                )
            );

    for (
        int row = startRow;
        row <= endRow;
        ++row
        )
    {
        for (
            int column = startColumn;
            column <= endColumn;
            ++column
            )
        {
            if (
                isSolidTile(
                    row,
                    column
                    )
                )
            {
                return true;
            }
        }
    }

    return false;
}


bool PlayerController::isGroundBelow(
    qreal x,
    qreal y
    ) const
{
    if (
        !m_map ||
        m_map->isEmpty()
        )
    {
        return false;
    }

    const qreal tileSize =
        Constants::TILE_SIZE;

    QRectF feetRect(
        x + 5.0,
        y + tileSize - 0.5,
        tileSize - 10.0,
        2.0
        );

    int startColumn =
        static_cast<int>(
            std::floor(
                feetRect.left() /
                tileSize
                )
            );

    int endColumn =
        static_cast<int>(
            std::floor(
                (
                    feetRect.right() -
                    0.001
                    ) /
                tileSize
                )
            );

    int row =
        static_cast<int>(
            std::floor(
                feetRect.bottom() /
                tileSize
                )
            );

    for (
        int column = startColumn;
        column <= endColumn;
        ++column
        )
    {
        if (
            isSolidTile(
                row,
                column
                )
            )
        {
            return true;
        }
    }

    return false;
}

void PlayerController::checkTileTriggers(
    qreal x,
    qreal y
    )
{
    if (
        !m_map ||
        m_map->isEmpty() ||
        !m_player
        )
    {
        return;
    }

    const qreal tileSize =
        Constants::TILE_SIZE;

    QRectF playerRect(
        x + 3.0,
        y + 3.0,
        tileSize - 6.0,
        tileSize - 6.0
        );

    int startColumn =
        static_cast<int>(
            std::floor(
                playerRect.left() /
                tileSize
                )
            );

    int endColumn =
        static_cast<int>(
            std::floor(
                (
                    playerRect.right() -
                    0.001
                    ) /
                tileSize
                )
            );

    int startRow =
        static_cast<int>(
            std::floor(
                playerRect.top() /
                tileSize
                )
            );

    int endRow =
        static_cast<int>(
            std::floor(
                (
                    playerRect.bottom() -
                    0.001
                    ) /
                tileSize
                )
            );

    int height =
        m_map->size();

    int width =
        (*m_map)[0].size();

    for (
        int row = startRow;
        row <= endRow;
        ++row
        )
    {
        for (
            int column = startColumn;
            column <= endColumn;
            ++column
            )
        {
            if (
                row < 0 ||
                row >= height ||
                column < 0 ||
                column >= width
                )
            {
                continue;
            }

            int tile =
                (*m_map)[row][column];

            if (
                tile ==
                    Constants::TILE_RED_BLOCK ||
                tile ==
                    Constants::TILE_LAVA
                )
            {
                m_player->takeDamage(1);
            }
        }
    }
}