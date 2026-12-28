#ifndef GAME_H
#define GAME_H

#include <QObject>
#include <QTimer>
#include <QVector>
#include <QPointF>
#include <QRectF>
#include <QElapsedTimer>

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsSimpleTextItem>

#include <QKeyEvent>
#include <QMouseEvent>

#include "player.h"
#include "playercontroller.h"

class PuzzleManager;
class PlayMusic;

class Game : public QObject
{
    Q_OBJECT

public:
    explicit Game(QObject* parent = nullptr);
    ~Game();

    void init(int screenWidth, int screenHeight, QGraphicsView* view);
    QGraphicsScene* getScene() const;

    void handleKeyPress(QKeyEvent* event);
    void handleKeyRelease(QKeyEvent* event);
    void handleMousePress(QMouseEvent* event);

private:
    struct Enemy
    {
        QPointF pos;
        qreal velocityX = 0.0;
        qreal velocityY = 0.0;
        int hp = 3;
        QGraphicsPixmapItem* item = nullptr;
        QElapsedTimer damageTimer;
        int platformIndex = -1;
    };

    struct Bullet
    {
        QPointF pos;
        int dirX = 1;
        QGraphicsRectItem* item = nullptr;
    };

    struct MovingPlatform
    {
        QPointF startPos;
        qreal offsetY = 0.0;
        qreal distance = 0.0;
        qreal speed = 1.2;
        int direction = 1;
        int lengthTiles = 3;
        QGraphicsRectItem* item = nullptr;
    };

    struct LaserTrap
    {
        QPointF pos;
        int direction = 0;
        QGraphicsPixmapItem* item = nullptr;
        QGraphicsRectItem* beam = nullptr;
        QElapsedTimer timer;
        QElapsedTimer damageTimer;
        bool damageApplied = false;
        bool active = false;
    };

    void generateRandomLevel(int screenWidth, int screenHeight);
    void renderMap();

    void gameLoop();
    void updateGraphics();

    void respawnPlayer();
    void updateFragileWalls();

    void updateEnemies();
    bool enemyCollision(const Enemy& enemy, qreal x, qreal y) const;
    bool enemyGroundBelow(const Enemy& enemy) const;

    void spawnBullet();
    void updateBullets();

    void updateMines();
    void explodeMine(int mineRow, int mineColumn);
    bool creatureCanSeeMine(QPointF minePos, QPointF creaturePos);

    void createLaserTraps();
    void updateLasers();
    void fireLaser(LaserTrap& laser);

    void createMovingPlatforms();
    void updateMovingPlatforms();
    void resolvePlayerMovingPlatform();
    void resolveEnemyMovingPlatforms();

    bool hasLineOfSight(QPointF from, QPointF to);

    void updateShield();
    void updateArrowDirection();
    void updateHpBars();
    void checkPlayerDamageSound();

    //головоломки

    void createPuzzleMarkers();
    void updatePuzzleMarkers();
    void updateExitForceField();
    void clearPuzzleMarker(int index);
    bool allPuzzlesSolved() const;

    QGraphicsScene* m_scene;
    QTimer* m_timer;
    QGraphicsView* m_view;

    Player* m_player;
    PlayerController* m_controller;
    PuzzleManager* m_puzzleManager;
    PlayMusic* m_audio = nullptr;
    int m_lastPlayerHp = 100;
    QElapsedTimer m_damageSoundTimer;
    bool m_walkSoundOn = false;
    QGraphicsPixmapItem* m_playerItem;
    QGraphicsPolygonItem* m_arrowItem;
    QGraphicsRectItem* m_shieldItem;
    bool m_isShieldActive;
    int m_playerDirection;

    QVector<QGraphicsRectItem*> m_hpBars;
    QVector<QGraphicsPixmapItem*> m_hpHeartItems;

    QVector<QVector<int>> m_map;
    QVector<QGraphicsPixmapItem*> m_mapItems;
    int m_mapWidth;
    int m_mapHeight;
    int m_spawnR;
    int m_spawnC;

    QVector<Enemy> m_enemies;
    QVector<Bullet> m_bullets;
    QVector<LaserTrap> m_lasers;
    QVector<MovingPlatform> m_movingPlatforms;
    int m_playerPlatformIndex = -1;


    struct PuzzleMarker
    {
        QPointF pos;
        int puzzleIndex = 0;
        QGraphicsRectItem* item = nullptr;
        bool solved = false;
        qreal floatOffset = 0.0;
        qreal floatDirection = 1.0;
    };

    QVector<PuzzleMarker> m_puzzleMarkers;
    QVector<QGraphicsRectItem*> m_exitForceField;
    int m_exitR = -1;
    int m_exitC = -1;
    int m_solvedPuzzles = 0;
};

#endif
