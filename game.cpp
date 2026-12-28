#include "game.h"
#include "constants.h"
#include "textures.h"
#include "puzzlemanager.h"
#include "play_music.h"

#include <QRandomGenerator>
#include <QPainter>
#include <QDebug>
#include <QGraphicsSimpleTextItem>
#include <QFont>
#include <QCursor>
#include <QBrush>

#include <cmath>
#include <algorithm>

//9- боеприпасы на карте
static constexpr int TILE_AMMO_PICKUP = 9;

static constexpr int MAX_BLUE_BLOCKS = 5;
static constexpr int START_AMMO = 5;
static constexpr int AMMO_PICKUP_AMOUNT = 5;

//Ресурсы сохраняются между уровнями
static int g_blueBlocks = MAX_BLUE_BLOCKS;
static int g_ammo = START_AMMO;

//HUD
static QGraphicsPixmapItem* g_blueIcon = nullptr;
static QGraphicsSimpleTextItem* g_blueText = nullptr;

static QGraphicsPixmapItem* g_ammoIcon = nullptr;
static QGraphicsSimpleTextItem* g_ammoText = nullptr;

static QPixmap makeMinePixmap()
{
    return Textures::instance().getTexture("mine");
}

static QPixmap makeFragileWallPixmap()
{
    return Textures::instance().getTexture("fragile_wall");
}

static QPixmap makeLaserPixmap()
{
    return Textures::instance().getTexture("laser");
}

Game::Game(QObject* parent)
    : QObject(parent),
    m_scene(new QGraphicsScene(this)),
    m_timer(new QTimer(this)),
    m_view(nullptr),
    m_player(nullptr),
    m_controller(nullptr),
    m_puzzleManager(new PuzzleManager(this)),
    m_playerItem(nullptr),
    m_arrowItem(nullptr),
    m_shieldItem(nullptr),
    m_isShieldActive(false),
    m_playerDirection(1),
    m_mapWidth(0),
    m_mapHeight(0),
    m_spawnR(0),
    m_spawnC(0)
{
}

Game::~Game()
{
    delete m_player;
    delete m_controller;

    g_blueIcon = nullptr;
    g_blueText = nullptr;
    g_ammoIcon = nullptr;
    g_ammoText = nullptr;
}

void Game::init(
    int screenWidth,
    int screenHeight,
    QGraphicsView* view
    )
{
    m_view = view;

    //аудио уже создано в MainWindow (оно играет ещё в меню)
    m_audio = PlayMusic::instance();

    if (!m_audio)
    {
        m_audio = new PlayMusic(this);
        m_audio->playBackgroundMusic();
    }

    Textures::instance().loadTextures();

    const QPixmap cursorPixmap = Textures::instance().getTexture("cursor");
    if (m_view && !cursorPixmap.isNull())
        m_view->setCursor(QCursor(cursorPixmap, 0, 0));

    generateRandomLevel(
        screenWidth,
        screenHeight
        );

    m_player = new Player(
        m_spawnC * Constants::TILE_SIZE,
        m_spawnR * Constants::TILE_SIZE
        );

    m_controller = new PlayerController(
        m_player,
        &m_map
        );

    m_lastPlayerHp = m_player->getHp();
    m_damageSoundTimer.start();
    playSfx(PlayMusic::Sound::Spawn);

    m_playerItem =
        m_scene->addPixmap(
            Textures::instance().getTexture("player")
            );

    m_playerItem->setZValue(100);

    m_playerItem->setPos(
        m_player->getPosition()
        );

    m_arrowItem = nullptr;

    //щит

    m_shieldItem =
        m_scene->addRect(
            0,
            0,
            6,
            Constants::TILE_SIZE,
            QPen(Qt::NoPen),
            QBrush(QColor(0, 100, 0))
            );

    m_shieldItem->setZValue(102);
    m_shieldItem->setVisible(false);


    //ХП

    QPixmap heartTexture =
        Textures::instance().getTexture("player_heart");

    for (int i = 0; i < 5; ++i)
    {
        QGraphicsPixmapItem* heart =
            m_scene->addPixmap(
                heartTexture.scaled(36, 36, Qt::KeepAspectRatio, Qt::FastTransformation)
                );

        heart->setZValue(300);
        m_hpHeartItems.append(heart);
    }



    g_blueIcon =
        m_scene->addPixmap(
            Textures::instance()
                .getTexture("blue_block")
                .scaled(
                    20,
                    20,
                    Qt::KeepAspectRatio,
                    Qt::FastTransformation
                    )
            );

    g_blueIcon->setZValue(300);

    g_blueText =
        m_scene->addSimpleText(
            QString("x%1").arg(g_blueBlocks)
            );

    g_blueText->setBrush(Qt::white);
    g_blueText->setFont(
        QFont("Arial", 13, QFont::Bold)
        );
    g_blueText->setZValue(300);


    //HUD- боеприпасы


    g_ammoIcon =
        m_scene->addPixmap(
            Textures::instance()
                .getTexture("ammo")
                .scaled(
                    20,
                    20,
                    Qt::KeepAspectRatio,
                    Qt::FastTransformation
                    )
            );

    g_ammoIcon->setZValue(300);

    g_ammoText =
        m_scene->addSimpleText(
            QString("x%1").arg(g_ammo)
            );

    g_ammoText->setBrush(Qt::white);
    g_ammoText->setFont(
        QFont("Arial", 13, QFont::Bold)
        );
    g_ammoText->setZValue(300);


    connect(
        m_timer,
        &QTimer::timeout,
        this,
        &Game::gameLoop
        );

    m_timer->start(Constants::FRAME_TIME_MS);
}



//генератор уровня


void Game::generateRandomLevel(
    int screenWidth,
    int screenHeight
    )
{

    for (auto& marker : m_puzzleMarkers)
    {
        if (marker.item)
            delete marker.item;
    }
    m_puzzleMarkers.clear();

    for (auto* field : m_exitForceField)
    {
        if (field)
            delete field;
    }
    m_exitForceField.clear();

    m_solvedPuzzles = 0;
    m_exitR = -1;
    m_exitC = -1;

    if (m_puzzleManager)
        m_puzzleManager->reset();


    for (auto& laser : m_lasers)
    {
        if (laser.beam)
            delete laser.beam;
        if (laser.item)
            delete laser.item;
    }
    m_lasers.clear();

    for (auto& platform : m_movingPlatforms)
    {
        if (platform.item)
            delete platform.item;
    }
    m_movingPlatforms.clear();
    m_playerPlatformIndex = -1;

    for (auto& enemy : m_enemies)
    {
        if (enemy.item)
            delete enemy.item;
    }

    m_enemies.clear();


    for (auto& bullet : m_bullets)
    {
        if (bullet.item)
            delete bullet.item;
    }

    m_bullets.clear();


    //размер карты

    int baseWidth =
        screenWidth / Constants::TILE_SIZE;

    int baseHeight =
        screenHeight / Constants::TILE_SIZE;

    int multX =
        QRandomGenerator::global()->bounded(1, 6);

    int multY =
        QRandomGenerator::global()->bounded(1, 6);

    m_mapWidth =
        qMax(20, baseWidth * multX);

    m_mapHeight =
        qMax(15, baseHeight * multY);

    m_scene->setSceneRect(
        0,
        0,
        m_mapWidth * Constants::TILE_SIZE,
        m_mapHeight * Constants::TILE_SIZE
        );

    //каменная текстура повторяется на пустых участках уровня.
    const QPixmap background =
        Textures::instance().getTexture("background");
    if (!background.isNull())
        m_scene->setBackgroundBrush(QBrush(background));
    else
        m_scene->setBackgroundBrush(QBrush(QColor(35, 35, 35)));

    m_map =
        QVector<QVector<int>>(
            m_mapHeight,
            QVector<int>(
                m_mapWidth,
                Constants::TILE_EMPTY
                )
            );


    //границы


    for (int r = 0; r < m_mapHeight; ++r)
    {
        for (int c = 0; c < m_mapWidth; ++c)
        {
            if (
                r == 0 ||
                r == m_mapHeight - 1 ||
                c == 0 ||
                c == m_mapWidth - 1
                )
            {
                m_map[r][c] =
                    Constants::TILE_WALL;
            }
        }
    }


    //платформы


    struct PlatformInfo
    {
        int row;
        int col;
        int length;
    };

    QVector<PlatformInfo> createdPlatforms;

    int numPlatforms =
        12 * multX * multY;

    int attempts = 0;

    while (
        createdPlatforms.size() < numPlatforms &&
        attempts < 700
        )
    {
        ++attempts;

        if (m_mapWidth < 10 || m_mapHeight < 10)
            break;

        int platRow =
            QRandomGenerator::global()->bounded(
                3,
                m_mapHeight - 4
                );

        int platCol =
            QRandomGenerator::global()->bounded(
                2,
                m_mapWidth - 7
                );

        int length =
            QRandomGenerator::global()->bounded(
                2,
                7
                );

        bool tooClose = false;

        for (const auto& p : createdPlatforms)
        {
            int distRow =
                std::abs(
                    p.row - platRow
                    );

            int pEnd =
                p.col + p.length;

            int currentEnd =
                platCol + length;

            bool horizontalOverlap =
                !(
                    currentEnd + 2 < p.col ||
                    platCol > pEnd + 2
                    );

            if (
                distRow < 3 &&
                horizontalOverlap
                )
            {
                tooClose = true;
                break;
            }
        }

        if (tooClose)
            continue;

        createdPlatforms.append(
            {
                platRow,
                platCol,
                length
            }
            );

        for (int c = 0; c < length; ++c)
        {
            int x = platCol + c;

            if (
                x > 0 &&
                x < m_mapWidth - 1
                )
            {
                m_map[platRow][x] =
                    Constants::TILE_WALL;
            }
        }
    }

    int protrusions =
        qMax(
            10,
            8 * multX * multY
            );

    for (int i = 0; i < protrusions; ++i)
    {
        int type =
            QRandomGenerator::global()->bounded(4);

        int length =
            QRandomGenerator::global()->bounded(1, 5);

        //левая стена

        if (type == 0)
        {
            int r =
                QRandomGenerator::global()->bounded(
                    2,
                    m_mapHeight - 2
                    );

            for (int d = 1; d <= length; ++d)
            {
                int c = d;

                if (
                    c < m_mapWidth - 1 &&
                    m_map[r][c] ==
                        Constants::TILE_EMPTY
                    )
                {
                    m_map[r][c] =
                        Constants::TILE_WALL;
                }
            }
        }


        //правая стена


        else if (type == 1)
        {
            int r =
                QRandomGenerator::global()->bounded(
                    2,
                    m_mapHeight - 2
                    );

            for (int d = 1; d <= length; ++d)
            {
                int c =
                    m_mapWidth - 1 - d;

                if (
                    c > 0 &&
                    m_map[r][c] ==
                        Constants::TILE_EMPTY
                    )
                {
                    m_map[r][c] =
                        Constants::TILE_WALL;
                }
            }
        }


        //потолок- сталактит


        else if (type == 2)
        {
            int c =
                QRandomGenerator::global()->bounded(
                    2,
                    m_mapWidth - 2
                    );

            for (int d = 1; d <= length; ++d)
            {
                int r = d;

                if (
                    r < m_mapHeight - 1 &&
                    m_map[r][c] ==
                        Constants::TILE_EMPTY
                    )
                {
                    m_map[r][c] =
                        Constants::TILE_WALL;
                }
            }
        }

        //свисающий нарост с платформы

        else
        {
            if (createdPlatforms.isEmpty())
                continue;

            const auto& p =
                createdPlatforms[
                    QRandomGenerator::global()
                        ->bounded(
                            createdPlatforms.size()
                            )
            ];

            int c =
                p.col +
                QRandomGenerator::global()
                    ->bounded(p.length);

            for (int d = 1; d <= length; ++d)
            {
                int r = p.row + d;

                if (
                    r > 0 &&
                    r < m_mapHeight - 1 &&
                    c > 0 &&
                    c < m_mapWidth - 1 &&
                    m_map[r][c] ==
                        Constants::TILE_EMPTY
                    )
                {
                    m_map[r][c] =
                        Constants::TILE_WALL;
                }
            }
        }
    }


    //спавн


    m_spawnR =
        QRandomGenerator::global()->bounded(
            2,
            qMax(3, m_mapHeight - 4)
            );

    m_spawnC =
        QRandomGenerator::global()->bounded(
            2,
            qMax(3, m_mapWidth / 3)
            );

    m_map[m_spawnR][m_spawnC] =
        Constants::TILE_VIOLET;

    if (m_spawnR + 1 < m_mapHeight - 1)
    {
        m_map[m_spawnR + 1][m_spawnC] =
            Constants::TILE_VIOLET;
    }

    if (m_spawnR + 2 < m_mapHeight - 1)
    {
        m_map[m_spawnR + 2][m_spawnC] =
            Constants::TILE_WALL;
    }


    //выход


    int exitR =
        QRandomGenerator::global()->bounded(
            2,
            qMax(3, m_mapHeight - 4)
            );

    int exitC =
        QRandomGenerator::global()->bounded(
            qMax(4, m_mapWidth * 2 / 3),
            qMax(
                qMax(5, m_mapWidth - 2),
                qMax(4, m_mapWidth * 2 / 3) + 1
                )
            );

    exitC =
        qBound(
            2,
            exitC,
            m_mapWidth - 2
            );

    m_exitR = exitR;
    m_exitC = exitC;

    m_map[exitR][exitC] =
        Constants::TILE_ORANGE;

    if (exitR + 1 < m_mapHeight - 1)
    {
        m_map[exitR + 1][exitC] =
            Constants::TILE_ORANGE;
    }


    int greenCount =
        QRandomGenerator::global()
            ->bounded(0, 11);

    for (int i = 0; i < greenCount; ++i)
    {
        bool placed = false;

        for (int attempt = 0;
             attempt < 100 && !placed;
             ++attempt)
        {
            int r =
                QRandomGenerator::global()->bounded(
                    1,
                    m_mapHeight - 2
                    );

            int c =
                QRandomGenerator::global()->bounded(
                    1,
                    m_mapWidth - 1
                    );

            if (
                m_map[r][c] ==
                    Constants::TILE_EMPTY &&
                m_map[r + 1][c] ==
                    Constants::TILE_WALL
                )
            {
                m_map[r][c] =
                    Constants::TILE_GREEN_BLOCK;

                placed = true;
            }
        }
    }


    //ящики боеприпасов


    int ammoPickups =
        QRandomGenerator::global()
            ->bounded(1, 5);

    for (int i = 0; i < ammoPickups; ++i)
    {
        bool placed = false;

        for (int attempt = 0;
             attempt < 100 && !placed;
             ++attempt)
        {
            int r =
                QRandomGenerator::global()->bounded(
                    1,
                    m_mapHeight - 2
                    );

            int c =
                QRandomGenerator::global()->bounded(
                    1,
                    m_mapWidth - 1
                    );

            if (
                m_map[r][c] ==
                    Constants::TILE_EMPTY &&
                m_map[r + 1][c] ==
                    Constants::TILE_WALL
                )
            {
                m_map[r][c] =
                    TILE_AMMO_PICKUP;

                placed = true;
            }
        }
    }

    //мины

    int mineCount =
        QRandomGenerator::global()->bounded(3, 9);

    for (int i = 0; i < mineCount; ++i)
    {
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            int r = QRandomGenerator::global()->bounded(2, m_mapHeight - 2);
            int c = QRandomGenerator::global()->bounded(2, m_mapWidth - 2);

            if (m_map[r][c] == Constants::TILE_EMPTY)
            {
                m_map[r][c] = Constants::TILE_MINE;
                break;
            }
        }
    }

    //хлипкие стенки

    int fragileCount =
        QRandomGenerator::global()->bounded(10, 26);

    for (int i = 0; i < fragileCount; ++i)
    {
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            int r = QRandomGenerator::global()->bounded(2, m_mapHeight - 2);
            int c = QRandomGenerator::global()->bounded(2, m_mapWidth - 2);

            if (m_map[r][c] == Constants::TILE_EMPTY)
            {
                m_map[r][c] = Constants::TILE_FRAGILE_WALL;
                break;
            }
        }
    }

    //лазеры

    int laserCount =
        QRandomGenerator::global()->bounded(2, 6);

    for (int i = 0; i < laserCount; ++i)
    {
        for (int attempt = 0; attempt < 100; ++attempt)
        {
            int r = QRandomGenerator::global()->bounded(2, m_mapHeight - 2);
            int c = QRandomGenerator::global()->bounded(2, m_mapWidth - 2);

            if (m_map[r][c] == Constants::TILE_EMPTY)
            {
                m_map[r][c] = Constants::TILE_LASER;
                break;
            }
        }
    }

    //НПС

    int enemyCount =
        3 * multX * multY;

    for (int i = 0;
         i < enemyCount;
         ++i)
    {
        int er =
            QRandomGenerator::global()->bounded(
                2,
                m_mapHeight - 2
                );

        int ec =
            QRandomGenerator::global()->bounded(
                2,
                m_mapWidth - 2
                );

        if (
            m_map[er][ec] !=
            Constants::TILE_EMPTY
            )
        {
            continue;
        }

        Enemy enemy;

        enemy.pos =
            QPointF(
                ec * Constants::TILE_SIZE,
                er * Constants::TILE_SIZE
                );

        enemy.velocityX = 0.0;
        enemy.velocityY = 0.0;
        enemy.hp = 3;

        enemy.item =
            m_scene->addPixmap(
                Textures::instance().getTexture("enemy")
                );

        enemy.item->setPos(
            enemy.pos
            );

        enemy.item->setZValue(90);

        enemy.damageTimer.start();

        m_enemies.append(enemy);
    }

    renderMap();

    createLaserTraps();
    createMovingPlatforms();

    createPuzzleMarkers();
    updateExitForceField();
}


//головоломки-маркеры

void Game::createPuzzleMarkers()
{
    if (m_mapWidth < 12 || m_mapHeight < 10)
        return;

    QVector<QPoint> positions;
    int attempts = 0;

    while (positions.size() < Constants::PUZZLE_COUNT && attempts < 1500)
    {
        ++attempts;

        int r = QRandomGenerator::global()->bounded(2, m_mapHeight - 2);
        int c = QRandomGenerator::global()->bounded(2, m_mapWidth - 2);

        if (m_map[r][c] != Constants::TILE_EMPTY)
            continue;

        if (qAbs(r - m_spawnR) <= 4 && qAbs(c - m_spawnC) <= 4)
            continue;

        if (qAbs(r - m_exitR) <= 4 && qAbs(c - m_exitC) <= 4)
            continue;

        bool tooClose = false;
        for (const QPoint& p : positions)
        {
            if (qAbs(p.x() - r) <= 5 && qAbs(p.y() - c) <= 5)
            {
                tooClose = true;
                break;
            }
        }

        if (tooClose)
            continue;

        positions.append(QPoint(r, c));
    }

    if (positions.size() < Constants::PUZZLE_COUNT)
    {
        for (int r = 1; r < m_mapHeight - 1 && positions.size() < Constants::PUZZLE_COUNT; ++r)
        {
            for (int c = 1; c < m_mapWidth - 1 && positions.size() < Constants::PUZZLE_COUNT; ++c)
            {
                if (m_map[r][c] != Constants::TILE_EMPTY)
                    continue;

                if (qAbs(r - m_spawnR) <= 2 && qAbs(c - m_spawnC) <= 2)
                    continue;

                if (qAbs(r - m_exitR) <= 2 && qAbs(c - m_exitC) <= 2)
                    continue;

                bool used = false;
                for (const QPoint& p : positions)
                {
                    if (p.x() == r && p.y() == c)
                    {
                        used = true;
                        break;
                    }
                }

                if (!used)
                    positions.append(QPoint(r, c));
            }
        }
    }

    for (int i = 0; i < positions.size(); ++i)
    {
        const int r = positions[i].x();
        const int c = positions[i].y();

        PuzzleMarker marker;
        marker.puzzleIndex = i;
        marker.pos = QPointF(
            c * Constants::TILE_SIZE + Constants::TILE_SIZE * 0.5 - 7,
            r * Constants::TILE_SIZE + Constants::TILE_SIZE * 0.5 - 7
            );

        marker.item = m_scene->addRect(
            0,
            0,
            14,
            14,
            QPen(QColor(110, 85, 45), 1),
            QBrush(QColor(225, 205, 155))
            );

        marker.item->setPos(marker.pos);
        marker.item->setZValue(155);
        m_puzzleMarkers.append(marker);
    }
}


void Game::updatePuzzleMarkers()
{
    if (!m_player || !m_puzzleManager)
        return;

    const QRectF playerRect(
        m_player->getPosition(),
        QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
        );

    for (int i = 0; i < m_puzzleMarkers.size(); ++i)
    {
        PuzzleMarker& marker = m_puzzleMarkers[i];

        if (marker.solved || !marker.item)
            continue;

        marker.floatOffset += 0.12 * marker.floatDirection;

        if (marker.floatOffset >= 3.0)
        {
            marker.floatOffset = 3.0;
            marker.floatDirection = -1.0;
        }
        else if (marker.floatOffset <= -3.0)
        {
            marker.floatOffset = -3.0;
            marker.floatDirection = 1.0;
        }

        marker.item->setPos(
            marker.pos.x(),
            marker.pos.y() + marker.floatOffset
            );

        if (!playerRect.intersects(marker.item->sceneBoundingRect()))
            continue;

        playSfx(PlayMusic::Sound::Pickup);

        if (m_audio && m_walkSoundOn)
        {
            m_audio->stopWalk();
            m_walkSoundOn = false;
        }

        QWidget* parent = m_view ? m_view->window() : nullptr;

        const bool timerWasActive = m_timer && m_timer->isActive();
        if (timerWasActive)
            m_timer->stop();

        const bool solved =
            m_puzzleManager->openPuzzle(marker.puzzleIndex, parent);

        if (timerWasActive)
            m_timer->start(Constants::FRAME_TIME_MS);

        if (!solved)
            continue;

        playSfx(PlayMusic::Sound::PuzzleSuccess);

        marker.solved = true;
        ++m_solvedPuzzles;

        clearPuzzleMarker(i);
        updateExitForceField();
    }
}


void Game::clearPuzzleMarker(int index)
{
    if (index < 0 || index >= m_puzzleMarkers.size())
        return;

    if (m_puzzleMarkers[index].item)
    {
        delete m_puzzleMarkers[index].item;
        m_puzzleMarkers[index].item = nullptr;
    }
}


bool Game::allPuzzlesSolved() const
{
    return m_solvedPuzzles >= Constants::PUZZLE_COUNT;
}


void Game::updateExitForceField()
{
    for (auto* field : m_exitForceField)
    {
        if (field)
            delete field;
    }
    m_exitForceField.clear();

    if (allPuzzlesSolved())
        return;

    if (m_exitR < 0 || m_exitC < 0)
        return;


    int fieldC = m_exitC - 2;
    if (fieldC < 1)
        fieldC = m_exitC + 2;

    for (int r = m_exitR; r <= m_exitR + 1 && r < m_mapHeight; ++r)
    {
        QGraphicsRectItem* field = m_scene->addRect(
            0,
            0,
            5,
            Constants::TILE_SIZE,
            QPen(Qt::NoPen),
            QBrush(QColor(170, 40, 220, 220))
            );

        field->setPos(
            fieldC * Constants::TILE_SIZE + Constants::TILE_SIZE * 0.43,
            r * Constants::TILE_SIZE
            );
        field->setZValue(140);
        m_exitForceField.append(field);
    }
}

QGraphicsScene* Game::getScene() const
{
    return m_scene;
}

//рендер карты

void Game::renderMap()
{
    qDeleteAll(m_mapItems);
    m_mapItems.clear();

    const int mapHeight = m_map.size();
    if (mapHeight == 0)
        return;

    const int mapWidth = m_map[0].size();

    for (int r = 0; r < mapHeight; ++r)
    {
        for (int c = 0; c < mapWidth; ++c)
        {
            const int tile = m_map[r][c];

            if (tile == Constants::TILE_EMPTY ||
                tile == Constants::TILE_LASER)
                continue;

            QString texKey;

            if (tile == Constants::TILE_MINE)
                texKey = "mine";
            else if (tile == Constants::TILE_FRAGILE_WALL)
                texKey = "fragile_wall";
            else if (tile == Constants::TILE_WALL)
                texKey = "wall";
            else if (tile == Constants::TILE_LAVA)
                texKey = "lava";
            else if (tile == Constants::TILE_GREEN_BLOCK ||
                     tile == Constants::TILE_HEAL)
                texKey = "heal";
            else if (tile == Constants::TILE_VIOLET)
                texKey = "violet";
            else if (tile == Constants::TILE_ORANGE)
                texKey = "orange";
            else if (tile == Constants::TILE_BLUE_BLOCK)
                texKey = "blue_block";
            else if (tile == TILE_AMMO_PICKUP)
                texKey = "ammo";

            if (texKey.isEmpty())
                continue;

            const QPixmap texture =
                Textures::instance().getTexture(texKey);
            if (texture.isNull())
                continue;

            QGraphicsPixmapItem* item = m_scene->addPixmap(texture);
            item->setPos(c * Constants::TILE_SIZE,
                         r * Constants::TILE_SIZE);
            item->setZValue(0);
            m_mapItems.append(item);
        }
    }
}

void Game::handleKeyPress(QKeyEvent* event)
{
    if (!event)
        return;

    if (m_controller)
    {
        m_controller->handleKeyPress(event);
    }

    if (
        event->key() == Qt::Key_A ||
        event->key() == Qt::Key_Left
        )
    {
        m_playerDirection = -1;
    }
    else if (
        event->key() == Qt::Key_D ||
        event->key() == Qt::Key_Right
        )
    {
        m_playerDirection = 1;
    }

    if (
        event->key() == Qt::Key_E ||
        event->nativeVirtualKey() == 0x45 ||
        event->text() == "у" ||
        event->text() == "У"
        )
    {
        spawnBullet();
    }

    if (
        event->key() == Qt::Key_Q ||
        event->nativeVirtualKey() == 0x51 ||
        event->text() == "й" ||
        event->text() == "Й"
        )
    {
        m_isShieldActive = true;
    }
}

void Game::handleKeyRelease(QKeyEvent* event)
{
    if (!event)
        return;

    if (m_controller)
    {
        m_controller->handleKeyRelease(event);
    }

    if (
        event->key() == Qt::Key_Q ||
        event->nativeVirtualKey() == 0x51 ||
        event->text() == "й" ||
        event->text() == "Й"
        )
    {
        m_isShieldActive = false;
    }
}


//мышь

void Game::handleMousePress(QMouseEvent* event)
{
    if (!m_view || !event)
        return;

    QPointF scenePos =
        m_view->mapToScene(
            event->pos()
            );

    int c =
        static_cast<int>(
            scenePos.x()
            ) / Constants::TILE_SIZE;

    int r =
        static_cast<int>(
            scenePos.y()
            ) / Constants::TILE_SIZE;

    if (
        r < 0 ||
        r >= m_map.size() ||
        c < 0 ||
        c >= m_map[0].size()
        )
    {
        return;
    }
    //поставить синий блок

    if (
        event->button() ==
            Qt::LeftButton &&
        m_map[r][c] ==
            Constants::TILE_EMPTY &&
        g_blueBlocks > 0
        )
    {
        m_map[r][c] =
            Constants::TILE_BLUE_BLOCK;

        --g_blueBlocks;

        playSfx(PlayMusic::Sound::PlacePlatform);

        renderMap();
    }

    //сломать синий блок

    else if (
        event->button() ==
            Qt::RightButton &&
        m_map[r][c] ==
            Constants::TILE_BLUE_BLOCK
        )
    {
        m_map[r][c] =
            Constants::TILE_EMPTY;

        g_blueBlocks =
            qMin(
                MAX_BLUE_BLOCKS,
                g_blueBlocks + 1
                );

        playSfx(PlayMusic::Sound::Break);

        renderMap();
    }
}

//патроны


void Game::spawnBullet()
{
    if (!m_player)
        return;

    //патроны закончились
    if (g_ammo <= 0)
        return;

    Bullet b;

    b.dirX =
        m_playerDirection;

    QPointF pPos =
        m_player->getPosition();

    int startX =
        (b.dirX == 1)
            ? pPos.x() +
                  Constants::TILE_SIZE
            : pPos.x() - 20;

    b.pos =
        QPointF(
            startX,
            pPos.y() +
                Constants::TILE_SIZE / 2 - 3
            );

    b.item =
        m_scene->addRect(
            0,
            0,
            20,
            6,
            QPen(Qt::NoPen),
            QBrush(QColor(0, 100, 0))
            );

    b.item->setPos(b.pos);
    b.item->setZValue(150);

    m_bullets.append(b);

    --g_ammo;

    playSfx(PlayMusic::Sound::Shoot);
}


bool Game::hasLineOfSight(
    QPointF from,
    QPointF to
    )
{
    int steps = 20;

    for (int i = 1;
         i <= steps;
         ++i)
    {
        QPointF p =
            from +
            (to - from) *
                (
                    static_cast<double>(i) /
                    steps
                    );

        int c =
            static_cast<int>(
                p.x()
                ) / Constants::TILE_SIZE;

        int r =
            static_cast<int>(
                p.y()
                ) / Constants::TILE_SIZE;

        if (
            r >= 0 &&
            r < m_map.size() &&
            c >= 0 &&
            c < m_map[0].size()
            )
        {
            if (
                m_map[r][c] ==
                    Constants::TILE_WALL ||
                m_map[r][c] ==
                    Constants::TILE_BLUE_BLOCK ||
                m_map[r][c] ==
                    Constants::TILE_FRAGILE_WALL
                )
            {
                return false;
            }
        }
    }

    return true;
}

//враги

void Game::updateEnemies()
{
    if (!m_player)
        return;

    QPointF playerPos =
        m_player->getPosition();

    const qreal tileSize =
        Constants::TILE_SIZE;

    const qreal gravity = 0.5;
    const qreal maxFallSpeed = 12.0;
    const qreal enemySpeed = 1.5;

    for (int i = 0;
         i < m_enemies.size();
         ++i)
    {
        Enemy& enemy =
            m_enemies[i];

        if (!enemy.item)
            continue;

        //гравитация

        enemy.velocityY += gravity;

        if (
            enemy.velocityY >
            maxFallSpeed
            )
        {
            enemy.velocityY =
                maxFallSpeed;
        }

        //движение по X

        QPointF enemyPos =
            enemy.pos;

        double distance =
            std::hypot(
                playerPos.x() -
                    enemyPos.x(),
                playerPos.y() -
                    enemyPos.y()
                );

        if (
            distance <=
                5.0 * tileSize &&
            hasLineOfSight(
                enemyPos,
                playerPos
                )
            )
        {
            qreal dx = 0.0;

            if (
                enemyPos.x() <
                playerPos.x()
                )
            {
                dx = enemySpeed;
            }
            else if (
                enemyPos.x() >
                playerPos.x()
                )
            {
                dx = -enemySpeed;
            }

            if (dx != 0.0)
            {
                qreal newX =
                    enemyPos.x() + dx;

                if (
                    !enemyCollision(
                        enemy,
                        newX,
                        enemyPos.y()
                        )
                    )
                {
                    enemy.pos.setX(newX);
                }
                else
                {
                    enemy.velocityX = 0.0;
                }
            }
        }

        //движение по Y

        enemyPos =
            enemy.pos;

        qreal newY =
            enemyPos.y() +
            enemy.velocityY;

        if (
            !enemyCollision(
                enemy,
                enemyPos.x(),
                newY
                )
            )
        {
            enemy.pos.setY(newY);
        }
        else
        {


            if (enemy.velocityY > 0.0)
            {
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

                enemy.pos.setY(
                    row * tileSize -
                    tileSize
                    );
            }

            else if (
                enemy.velocityY < 0.0
                )
            {
                int row =
                    static_cast<int>(
                        std::floor(
                            newY /
                            tileSize
                            )
                        );

                enemy.pos.setY(
                    (row + 1) *
                    tileSize
                    );
            }

            enemy.velocityY = 0.0;
        }


        QRectF enemyRect(
            enemy.pos,
            QSizeF(
                tileSize,
                tileSize
                )
            );

        QRectF playerRect(
            playerPos,
            QSizeF(
                tileSize,
                tileSize
                )
            );

        if (
            enemyRect.intersects(
                playerRect
                )
            )
        {
            bool shieldBlocked = false;

            if (m_isShieldActive)
            {
                if (
                    m_playerDirection == 1 &&
                    enemy.pos.x() >
                        playerPos.x()
                    )
                {
                    shieldBlocked = true;
                }

                if (
                    m_playerDirection == -1 &&
                    enemy.pos.x() <
                        playerPos.x()
                    )
                {
                    shieldBlocked = true;
                }
            }

            if (
                enemy.pos.x() <
                playerPos.x()
                )
            {
                qreal pushedX =
                    playerPos.x() -
                    tileSize;

                if (
                    !enemyCollision(
                        enemy,
                        pushedX,
                        enemy.pos.y()
                        )
                    )
                {
                    enemy.pos.setX(
                        pushedX
                        );
                }
            }
            else
            {
                qreal pushedX =
                    playerPos.x() +
                    tileSize;

                if (
                    !enemyCollision(
                        enemy,
                        pushedX,
                        enemy.pos.y()
                        )
                    )
                {
                    enemy.pos.setX(
                        pushedX
                        );
                }
            }

            //урон

            if (
                !shieldBlocked &&
                enemy.damageTimer.elapsed() >=
                    1000
                )
            {
                m_player->takeDamage(20);

                enemy.damageTimer.restart();
            }
        }

        enemy.item->setPos(
            enemy.pos
            );
    }
}


bool Game::enemyCollision(
    const Enemy& enemy,
    qreal x,
    qreal y
    ) const
{
    Q_UNUSED(enemy);

    if (
        m_map.isEmpty()
        )
    {
        return false;
    }

    const qreal tileSize =
        Constants::TILE_SIZE;

    QRectF rect(
        x + 3.0,
        y + 2.0,
        tileSize - 6.0,
        tileSize - 3.0
        );

    int startColumn =
        static_cast<int>(
            std::floor(
                rect.left() /
                tileSize
                )
            );

    int endColumn =
        static_cast<int>(
            std::floor(
                (rect.right() - 0.001) /
                tileSize
                )
            );

    int startRow =
        static_cast<int>(
            std::floor(
                rect.top() /
                tileSize
                )
            );

    int endRow =
        static_cast<int>(
            std::floor(
                (rect.bottom() - 0.001) /
                tileSize
                )
            );

    for (
        int r = startRow;
        r <= endRow;
        ++r
        )
    {
        for (
            int c = startColumn;
            c <= endColumn;
            ++c
            )
        {
            if (
                r < 0 ||
                r >= m_map.size() ||
                c < 0 ||
                c >= m_map[0].size()
                )
            {
                return true;
            }

            int tile =
                m_map[r][c];

            if (
                tile ==
                    Constants::TILE_WALL ||
                tile ==
                    Constants::TILE_BLUE_BLOCK
                )
            {
                return true;
            }
        }
    }

    return false;
}

bool Game::enemyGroundBelow(
    const Enemy& enemy
    ) const
{
    const qreal tileSize =
        Constants::TILE_SIZE;

    QRectF feet(
        enemy.pos.x() + 5.0,
        enemy.pos.y() + tileSize,
        tileSize - 10.0,
        2.0
        );

    int row =
        static_cast<int>(
            std::floor(
                feet.bottom() /
                tileSize
                )
            );

    int startColumn =
        static_cast<int>(
            std::floor(
                feet.left() /
                tileSize
                )
            );

    int endColumn =
        static_cast<int>(
            std::floor(
                (feet.right() - 0.001) /
                tileSize
                )
            );

    for (
        int c = startColumn;
        c <= endColumn;
        ++c
        )
    {
        if (
            row >= 0 &&
            row < m_map.size() &&
            c >= 0 &&
            c < m_map[0].size()
            )
        {
            if (
                m_map[row][c] ==
                    Constants::TILE_WALL ||
                m_map[row][c] ==
                    Constants::TILE_BLUE_BLOCK
                )
            {
                return true;
            }
        }
    }

    //подвижные платформы также считаются землёй
    QRectF enemyFeet(
        enemy.pos.x() + 5.0,
        enemy.pos.y() + tileSize,
        tileSize - 10.0,
        2.0
        );

    for (const MovingPlatform& platform : m_movingPlatforms)
    {
        if (!platform.item)
            continue;

        QRectF platformRect(
            platform.item->pos().x(),
            platform.item->pos().y(),
            platform.lengthTiles * tileSize,
            tileSize / 3
            );

        if (enemyFeet.right() > platformRect.left() + 2 &&
            enemyFeet.left() < platformRect.right() - 2 &&
            std::abs(enemyFeet.bottom() - platformRect.top()) <= 4.0)
        {
            return true;
        }
    }

    return false;
}


void Game::updateBullets()
{
    for (
        int i = m_bullets.size() - 1;
        i >= 0;
        --i
        )
    {
        Bullet& b =
            m_bullets[i];

        b.pos.setX(
            b.pos.x() +
            b.dirX * 8.0
            );

        b.item->setPos(
            b.pos
            );

        int c =
            static_cast<int>(
                b.pos.x()
                ) / Constants::TILE_SIZE;

        int r =
            static_cast<int>(
                b.pos.y()
                ) / Constants::TILE_SIZE;

        bool hitWall = false;

        if (
            r < 0 ||
            r >= m_map.size() ||
            c < 0 ||
            c >= m_map[0].size()
            )
        {
            hitWall = true;
        }
        else if (
            m_map[r][c] ==
            Constants::TILE_FRAGILE_WALL
            )
        {
            m_map[r][c] = Constants::TILE_EMPTY;
            renderMap();
            playSfx(PlayMusic::Sound::Break);
            hitWall = true;
        }
        else if (
            m_map[r][c] ==
                Constants::TILE_WALL ||
            m_map[r][c] ==
                Constants::TILE_BLUE_BLOCK
            )
        {
            hitWall = true;
        }

        if (hitWall)
        {
            delete b.item;

            m_bullets.removeAt(i);

            continue;
        }

        QRectF bRect(
            b.pos,
            QSizeF(20, 6)
            );

        bool hitEnemy = false;

        for (
            int j = m_enemies.size() - 1;
            j >= 0;
            --j
            )
        {
            Enemy& enemy =
                m_enemies[j];

            QRectF eRect(
                enemy.pos,
                QSizeF(
                    Constants::TILE_SIZE,
                    Constants::TILE_SIZE
                    )
                );

            if (
                bRect.intersects(eRect)
                )
            {
                hitEnemy = true;

                enemy.hp--;

                playSfx(PlayMusic::Sound::Damage);

                if (enemy.hp <= 0)
                {
                    delete enemy.item;

                    m_enemies.removeAt(j);
                }

                break;
            }
        }

        if (hitEnemy)
        {
            delete b.item;

            m_bullets.removeAt(i);
        }
    }
}


void Game::updateFragileWalls()
{
    if (m_map.isEmpty())
        return;

    bool changed = false;

    if (m_player)
    {
        QRectF playerRect(
            m_player->getPosition(),
            QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
            );

        int r1 = qMax(0, static_cast<int>(std::floor(playerRect.top() / Constants::TILE_SIZE)));
        int r2 = qMin(m_mapHeight - 1, static_cast<int>(std::floor((playerRect.bottom() - 0.001) / Constants::TILE_SIZE)));
        int c1 = qMax(0, static_cast<int>(std::floor(playerRect.left() / Constants::TILE_SIZE)));
        int c2 = qMin(m_mapWidth - 1, static_cast<int>(std::floor((playerRect.right() - 0.001) / Constants::TILE_SIZE)));

        for (int r = r1; r <= r2; ++r)
        {
            for (int c = c1; c <= c2; ++c)
            {
                if (m_map[r][c] == Constants::TILE_FRAGILE_WALL)
                {
                    m_map[r][c] = Constants::TILE_EMPTY;
                    changed = true;
                }
            }
        }
    }

    for (const Enemy& enemy : m_enemies)
    {
        QRectF enemyRect(
            enemy.pos,
            QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
            );

        int r1 = qMax(0, static_cast<int>(std::floor(enemyRect.top() / Constants::TILE_SIZE)));
        int r2 = qMin(m_mapHeight - 1, static_cast<int>(std::floor((enemyRect.bottom() - 0.001) / Constants::TILE_SIZE)));
        int c1 = qMax(0, static_cast<int>(std::floor(enemyRect.left() / Constants::TILE_SIZE)));
        int c2 = qMin(m_mapWidth - 1, static_cast<int>(std::floor((enemyRect.right() - 0.001) / Constants::TILE_SIZE)));

        for (int r = r1; r <= r2; ++r)
        {
            for (int c = c1; c <= c2; ++c)
            {
                if (m_map[r][c] == Constants::TILE_FRAGILE_WALL)
                {
                    m_map[r][c] = Constants::TILE_EMPTY;
                    changed = true;
                }
            }
        }
    }

    if (changed)
    {
        renderMap();
        playSfx(PlayMusic::Sound::Break);
    }
}

//мины

bool Game::creatureCanSeeMine(QPointF minePos, QPointF creaturePos)
{
    const int steps = qMax(
        1,
        static_cast<int>(
            std::ceil(
                std::hypot(
                    minePos.x() - creaturePos.x(),
                    minePos.y() - creaturePos.y()
                    ) / 8.0
                )
            )
        );

    for (int i = 1; i < steps; ++i)
    {
        QPointF p = minePos +
                    (creaturePos - minePos) *
                        (static_cast<qreal>(i) / steps);

        int c = static_cast<int>(std::floor(p.x() / Constants::TILE_SIZE));
        int r = static_cast<int>(std::floor(p.y() / Constants::TILE_SIZE));

        if (r < 0 || r >= m_mapHeight || c < 0 || c >= m_mapWidth)
            return false;

        int tile = m_map[r][c];

        if (tile == Constants::TILE_WALL ||
            tile == Constants::TILE_BLUE_BLOCK ||
            tile == Constants::TILE_FRAGILE_WALL)
        {
            return false;
        }
    }

    return true;
}

void Game::explodeMine(int mineRow, int mineColumn)
{
    if (mineRow < 0 || mineRow >= m_mapHeight ||
        mineColumn < 0 || mineColumn >= m_mapWidth ||
        m_map[mineRow][mineColumn] != Constants::TILE_MINE)
    {
        return;
    }

    playSfx(PlayMusic::Sound::Explosion);

    QPointF minePos(
        mineColumn * Constants::TILE_SIZE + Constants::TILE_SIZE / 2,
        mineRow * Constants::TILE_SIZE + Constants::TILE_SIZE / 2
        );
    if (m_player)
    {
        QPointF playerCenter =
            m_player->getPosition() +
            QPointF(Constants::TILE_SIZE / 2, Constants::TILE_SIZE / 2);

        if (creatureCanSeeMine(minePos, playerCenter))
            m_player->takeDamage(200);
    }

    for (int i = m_enemies.size() - 1; i >= 0; --i)
    {
        Enemy& enemy = m_enemies[i];

        QPointF enemyCenter =
            enemy.pos +
            QPointF(Constants::TILE_SIZE / 2, Constants::TILE_SIZE / 2);

        if (creatureCanSeeMine(minePos, enemyCenter))
        {
            enemy.hp -= 200;

            playSfx(PlayMusic::Sound::Damage);

            if (enemy.hp <= 0)
            {
                delete enemy.item;
                m_enemies.removeAt(i);
            }
        }
    }


    const int radius = 5;

    for (int r = qMax(1, mineRow - radius);
         r <= qMin(m_mapHeight - 2, mineRow + radius);
         ++r)
    {
        for (int c = qMax(1, mineColumn - radius);
             c <= qMin(m_mapWidth - 2, mineColumn + radius);
             ++c)
        {
            if (m_map[r][c] != Constants::TILE_FRAGILE_WALL)
                continue;

            int dr = r - mineRow;
            int dc = c - mineColumn;

            if (dr * dr + dc * dc <= radius * radius)
                m_map[r][c] = Constants::TILE_EMPTY;
        }
    }

    m_map[mineRow][mineColumn] = Constants::TILE_EMPTY;
    renderMap();
}

void Game::updateMines()
{
    if (m_map.isEmpty())
        return;

    // Игрок
    if (m_player)
    {
        QRectF playerRect(
            m_player->getPosition(),
            QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
            );

        for (int r = 0; r < m_mapHeight; ++r)
        {
            for (int c = 0; c < m_mapWidth; ++c)
            {
                if (m_map[r][c] != Constants::TILE_MINE)
                    continue;

                QRectF mineRect(
                    c * Constants::TILE_SIZE,
                    r * Constants::TILE_SIZE,
                    Constants::TILE_SIZE,
                    Constants::TILE_SIZE
                    );

                if (playerRect.intersects(mineRect))
                {
                    explodeMine(r, c);
                    return;
                }
            }
        }
    }

    for (const Enemy& enemy : m_enemies)
    {
        QRectF enemyRect(
            enemy.pos,
            QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
            );

        for (int r = 0; r < m_mapHeight; ++r)
        {
            for (int c = 0; c < m_mapWidth; ++c)
            {
                if (m_map[r][c] != Constants::TILE_MINE)
                    continue;

                QRectF mineRect(
                    c * Constants::TILE_SIZE,
                    r * Constants::TILE_SIZE,
                    Constants::TILE_SIZE,
                    Constants::TILE_SIZE
                    );

                if (enemyRect.intersects(mineRect))
                {
                    explodeMine(r, c);
                    return;
                }
            }
        }
    }
}

void Game::createLaserTraps()
{
    for (int r = 0; r < m_mapHeight; ++r)
    {
        for (int c = 0; c < m_mapWidth; ++c)
        {
            if (m_map[r][c] != Constants::TILE_LASER)
                continue;

            LaserTrap laser;
            laser.pos = QPointF(
                c * Constants::TILE_SIZE,
                r * Constants::TILE_SIZE
                );

            laser.direction =
                QRandomGenerator::global()->bounded(2);

            laser.item =
                m_scene->addPixmap(Textures::instance().getTexture("laser"));

            laser.item->setPos(laser.pos);
            laser.item->setZValue(40);

            laser.beam =
                m_scene->addRect(
                    0, 0, 1, 1,
                    QPen(Qt::NoPen),
                    QBrush(QColor(255, 0, 0, 190))
                    );

            laser.beam->setZValue(35);
            laser.beam->setVisible(false);
            laser.timer.start();

            m_lasers.append(laser);
        }
    }
}

void Game::fireLaser(LaserTrap& laser)
{
    if (!laser.beam)
        return;

    const int tile = Constants::TILE_SIZE;
    const int startC = static_cast<int>(laser.pos.x()) / tile;
    const int startR = static_cast<int>(laser.pos.y()) / tile;

    int minC = startC;
    int maxC = startC;
    int minR = startR;
    int maxR = startR;

    if (laser.direction == 0)
    {
        int c = startC - 1;
        while (c > 0)
        {
            int t = m_map[startR][c];
            if (t == Constants::TILE_WALL ||
                t == Constants::TILE_BLUE_BLOCK ||
                t == Constants::TILE_FRAGILE_WALL)
                break;
            minC = c;
            --c;
        }

        c = startC + 1;
        while (c < m_mapWidth - 1)
        {
            int t = m_map[startR][c];
            if (t == Constants::TILE_WALL ||
                t == Constants::TILE_BLUE_BLOCK ||
                t == Constants::TILE_FRAGILE_WALL)
                break;
            maxC = c;
            ++c;
        }

        laser.beam->setRect(
            minC * tile,
            laser.pos.y() + tile / 2 - 2,
            (maxC - minC + 1) * tile,
            4
            );
    }
    else
    {
        int r = startR - 1;
        while (r > 0)
        {
            int t = m_map[r][startC];
            if (t == Constants::TILE_WALL ||
                t == Constants::TILE_BLUE_BLOCK ||
                t == Constants::TILE_FRAGILE_WALL)
                break;
            minR = r;
            --r;
        }

        r = startR + 1;
        while (r < m_mapHeight - 1)
        {
            int t = m_map[r][startC];
            if (t == Constants::TILE_WALL ||
                t == Constants::TILE_BLUE_BLOCK ||
                t == Constants::TILE_FRAGILE_WALL)
                break;
            maxR = r;
            ++r;
        }

        laser.beam->setRect(
            laser.pos.x() + tile / 2 - 2,
            minR * tile,
            4,
            (maxR - minR + 1) * tile
            );
    }

    laser.beam->setVisible(true);
    playSfx(PlayMusic::Sound::Laser);
    laser.active = true;
    laser.damageApplied = false;
    laser.timer.restart();
}

void Game::updateLasers()
{
    for (LaserTrap& laser : m_lasers)
    {
        if (!laser.active)
        {
            if (laser.timer.elapsed() >= 5000)
                fireLaser(laser);

            continue;
        }

        if (laser.beam)
        {
            const QRectF beamRect = laser.beam->rect();
            if (m_player) {
                const QRectF playerRect(m_player->getPosition(),
                                        QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE));
                if (beamRect.intersects(playerRect)) {
                    if (!laser.damageTimer.isValid() || laser.damageTimer.elapsed() >= 500) {
                        m_player->takeDamage(10);
                        laser.damageTimer.restart();
                    }
                } else {
                    laser.damageTimer.invalidate();
                }
            }
        }

        if (laser.timer.elapsed() >= 1000)
        {
            laser.active = false;
            laser.damageApplied = false;

            if (laser.beam)
                laser.beam->setVisible(false);

            laser.timer.restart();
        }
    }

    for (int i = m_enemies.size() - 1; i >= 0; --i)
    {
        if (m_enemies[i].hp <= 0)
        {
            delete m_enemies[i].item;
            m_enemies.removeAt(i);
        }
    }
}

void Game::createMovingPlatforms()
{
    int count =
        QRandomGenerator::global()->bounded(2, 6);

    for (int i = 0; i < count; ++i)
    {
        bool placed = false;

        for (int attempt = 0; attempt < 100 && !placed; ++attempt)
        {
            int row = QRandomGenerator::global()->bounded(2, m_mapHeight - 3);
            int col = QRandomGenerator::global()->bounded(2, m_mapWidth - 6);
            int length = QRandomGenerator::global()->bounded(2, 5);
            int travel = QRandomGenerator::global()->bounded(2, 11);

            bool free = true;

            if (row + travel >= m_mapHeight - 1)
                continue;

            for (int c = col; c < col + length; ++c)
            {
                if (c >= m_mapWidth - 1 || m_map[row][c] != Constants::TILE_EMPTY)
                {
                    free = false;
                    break;
                }
            }

            if (!free)
                continue;

            MovingPlatform platform;
            platform.startPos = QPointF(
                col * Constants::TILE_SIZE,
                row * Constants::TILE_SIZE
                );
            platform.offsetY = 0.0;
            platform.distance = travel * Constants::TILE_SIZE;
            platform.speed = 0.7 +
                             QRandomGenerator::global()->bounded(7) / 10.0;
            platform.direction = 1;
            platform.lengthTiles = length;

            platform.item =
                m_scene->addRect(
                    0,
                    0,
                    length * Constants::TILE_SIZE,
                    Constants::TILE_SIZE / 2,
                    QPen(QColor(15, 55, 90), 2),
                    QBrush(QColor(0, 190, 255))
                    );

            platform.item->setPos(platform.startPos);
            platform.item->setZValue(25);

            m_movingPlatforms.append(platform);
            placed = true;
        }
    }
}

void Game::updateMovingPlatforms()
{
    m_playerPlatformIndex = -1;

    for (int i = 0; i < m_movingPlatforms.size(); ++i)
    {
        MovingPlatform& platform = m_movingPlatforms[i];

        if (!platform.item)
            continue;

        qreal oldY = platform.item->y();

        platform.offsetY +=
            platform.speed * platform.direction;

        if (platform.offsetY >= platform.distance)
        {
            platform.offsetY = platform.distance;
            platform.direction = -1;
        }
        else if (platform.offsetY <= 0.0)
        {
            platform.offsetY = 0.0;
            platform.direction = 1;
        }

        qreal newY =
            platform.startPos.y() + platform.offsetY;

        platform.item->setPos(
            platform.startPos.x(),
            newY
            );

        qreal deltaY = newY - oldY;

        if (m_player)
        {
            QRectF playerRect(
                m_player->getPosition(),
                QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
                );

            QRectF platformRect(
                platform.startPos.x(),
                newY,
                platform.lengthTiles * Constants::TILE_SIZE,
                Constants::TILE_SIZE / 3
                );

            bool onTop =
                playerRect.right() > platformRect.left() + 2 &&
                playerRect.left() < platformRect.right() - 2 &&
                std::abs(playerRect.bottom() - platformRect.top()) <= 5.0;

            if (onTop)
            {
                m_player->setPosition(
                    m_player->getPosition().x(),
                    m_player->getPosition().y() + deltaY
                    );
                m_player->setGrounded(true);
                m_playerPlatformIndex = i;
            }
        }

        for (Enemy& enemy : m_enemies)
        {
            QRectF enemyRect(
                enemy.pos,
                QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
                );

            QRectF platformRect(
                platform.startPos.x(),
                newY,
                platform.lengthTiles * Constants::TILE_SIZE,
                Constants::TILE_SIZE / 3
                );

            bool onTop =
                enemyRect.right() > platformRect.left() + 2 &&
                enemyRect.left() < platformRect.right() - 2 &&
                std::abs(enemyRect.bottom() - platformRect.top()) <= 5.0;

            if (onTop)
            {
                enemy.pos.setY(enemy.pos.y() + deltaY);
                enemy.velocityY = 0.0;
                enemy.platformIndex = i;
            }
            else
            {
                enemy.platformIndex = -1;
            }
        }
    }
}

void Game::resolvePlayerMovingPlatform()
{
    if (!m_player)
        return;

    const qreal tolerance = 6.0;
    QPointF pos = m_player->getPosition();
    QRectF playerRect(
        pos,
        QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
        );

    for (int i = 0; i < m_movingPlatforms.size(); ++i)
    {
        const MovingPlatform& platform = m_movingPlatforms[i];
        if (!platform.item)
            continue;

        QRectF platformRect(
            platform.item->pos().x(),
            platform.item->pos().y(),
            platform.lengthTiles * Constants::TILE_SIZE,
            Constants::TILE_SIZE / 3
            );

        if (playerRect.right() > platformRect.left() + 2 &&
            playerRect.left() < platformRect.right() - 2 &&
            playerRect.bottom() >= platformRect.top() - tolerance &&
            playerRect.bottom() <= platformRect.top() + 14.0 &&
            m_player->getVelocityY() >= 0.0)
        {
            m_player->setPosition(
                pos.x(),
                platformRect.top() - Constants::TILE_SIZE
                );
            m_player->setVelocityY(0.0);
            m_player->setGrounded(true);
            m_playerPlatformIndex = i;
            return;
        }
    }
}

void Game::resolveEnemyMovingPlatforms()
{
    for (Enemy& enemy : m_enemies)
    {
        QRectF enemyRect(
            enemy.pos,
            QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
            );

        for (int i = 0; i < m_movingPlatforms.size(); ++i)
        {
            const MovingPlatform& platform = m_movingPlatforms[i];
            if (!platform.item)
                continue;

            QRectF platformRect(
                platform.item->pos().x(),
                platform.item->pos().y(),
                platform.lengthTiles * Constants::TILE_SIZE,
                Constants::TILE_SIZE / 3
                );

            if (enemyRect.right() > platformRect.left() + 2 &&
                enemyRect.left() < platformRect.right() - 2 &&
                enemyRect.bottom() >= platformRect.top() - 6.0 &&
                enemyRect.bottom() <= platformRect.top() + 14.0 &&
                enemy.velocityY >= 0.0)
            {
                enemy.pos.setY(
                    platformRect.top() - Constants::TILE_SIZE
                    );
                enemy.velocityY = 0.0;
                enemy.platformIndex = i;
                break;
            }
        }
    }
}



void Game::updateShield()
{
    if (
        !m_player ||
        !m_shieldItem
        )
    {
        return;
    }

    if (m_isShieldActive)
    {
        m_shieldItem->setVisible(true);

        QPointF pPos =
            m_player->getPosition();

        int shieldX =
            (m_playerDirection == 1)
                ? pPos.x() +
                      Constants::TILE_SIZE +
                      2
                : pPos.x() - 8;

        m_shieldItem->setPos(
            shieldX,
            pPos.y()
            );
    }
    else
    {
        m_shieldItem->setVisible(false);
    }
}



void Game::updateArrowDirection()
{

}


void Game::updateHpBars()
{
    if (
        !m_player ||
        !m_view
        )
    {
        return;
    }

    int currentHp =
        m_player->getHp();

    int activeBars =
        (currentHp + 19) / 20;

    activeBars =
        qBound(
            0,
            activeBars,
            5
            );

    QPointF topLeft =
        m_view->mapToScene(
            10,
            10
            );

    for (int i = 0; i < m_hpHeartItems.size(); ++i)
    {
        QGraphicsPixmapItem* heart = m_hpHeartItems[i];
        if (!heart)
            continue;

        heart->setVisible(i < activeBars);
        heart->setPos(
            topLeft.x() + i * 42,
            topLeft.y()
            );
    }


    if (
        g_blueIcon &&
        g_blueText
        )
    {
        qreal x =
            topLeft.x() + 260;

        qreal y =
            topLeft.y() - 2;

        g_blueIcon->setPos(
            x,
            y
            );

        g_blueText->setText(
            QString("x%1")
                .arg(g_blueBlocks)
            );

        g_blueText->setPos(
            x + 25,
            y
            );
    }

    if (
        g_ammoIcon &&
        g_ammoText
        )
    {
        qreal x =
            topLeft.x() + 340;

        qreal y =
            topLeft.y() - 2;

        g_ammoIcon->setPos(
            x,
            y
            );

        g_ammoText->setText(
            QString("x%1")
                .arg(g_ammo)
            );

        g_ammoText->setPos(
            x + 25,
            y
            );
    }
}


void Game::checkPlayerDamageSound()
{
    if (!m_player)
        return;

    const int hp = m_player->getHp();

    if (hp < m_lastPlayerHp &&
        (!m_damageSoundTimer.isValid() ||
         m_damageSoundTimer.elapsed() >= 250))
    {
        playSfx(PlayMusic::Sound::Damage);
        m_damageSoundTimer.restart();
    }

    m_lastPlayerHp = hp;
}


void Game::respawnPlayer()
{
    if (!m_player)
        return;

    checkPlayerDamageSound();

    m_player->setPosition(
        m_spawnC *
            Constants::TILE_SIZE,
        m_spawnR *
            Constants::TILE_SIZE
        );

    m_player->setHp(100);

    m_player->setVelocityX(0.0);
    m_player->setVelocityY(0.0);

    m_player->setGrounded(false);

    m_isShieldActive = false;
    m_playerPlatformIndex = -1;

    if (m_playerItem)
    {
        m_playerItem->setPos(
            m_player->getPosition()
            );
    }
}


void Game::gameLoop()
{


    updateMovingPlatforms();


    if (m_controller)
    {
        QPointF playerPositionBeforeMove;
        if (m_player)
            playerPositionBeforeMove = m_player->getPosition();

        m_controller->updatePosition();

        if (m_player && m_audio)
        {
            const bool walking =
                m_player->isGrounded() &&
                std::abs(m_player->getPosition().x() -
                         playerPositionBeforeMove.x()) > 0.01;

            if (walking && !m_walkSoundOn)
                m_audio->startWalk();
            else if (!walking && m_walkSoundOn)
                m_audio->stopWalk();

            m_walkSoundOn = walking;
        }

        resolvePlayerMovingPlatform();
        updateFragileWalls();

        updatePuzzleMarkers();

        if (m_player && !allPuzzlesSolved())
        {
            const QRectF playerRect(
                m_player->getPosition(),
                QSizeF(Constants::TILE_SIZE, Constants::TILE_SIZE)
                );

            bool touchedField = false;
            for (QGraphicsRectItem* field : m_exitForceField)
            {
                if (field && playerRect.intersects(field->sceneBoundingRect()))
                {
                    touchedField = true;
                    break;
                }
            }

            if (touchedField)
            {
                m_player->setPosition(playerPositionBeforeMove);
                m_player->setVelocityX(0.0);
            }
        }

        if (
            m_player &&
            m_player->getHp() <= 0
            )
        {
            respawnPlayer();
        }


        if (m_player)
        {
            QPointF pos =
                m_player->getPosition();

            int c =
                static_cast<int>(
                    pos.x() +
                    Constants::TILE_SIZE / 2
                    ) / Constants::TILE_SIZE;

            int r =
                static_cast<int>(
                    pos.y() +
                    Constants::TILE_SIZE / 2
                    ) / Constants::TILE_SIZE;

            if (
                r >= 0 &&
                r < m_map.size() &&
                c >= 0 &&
                c < m_map[0].size()
                )
            {
                int tile =
                    m_map[r][c];


                if (
                    tile ==
                        Constants::TILE_GREEN_BLOCK ||
                    tile ==
                        Constants::TILE_HEAL
                    )
                {

                    m_player->heal(20);

                    m_map[r][c] =
                        Constants::TILE_EMPTY;

                    renderMap();
                }


                else if (
                    tile ==
                    TILE_AMMO_PICKUP
                    )
                {
                    g_ammo +=
                        AMMO_PICKUP_AMOUNT;

                    m_map[r][c] =
                        Constants::TILE_EMPTY;

                    renderMap();
                }
            }
        }


        if (m_player)
        {
            QPointF pos =
                m_player->getPosition();

            int c =
                static_cast<int>(
                    pos.x() +
                    Constants::TILE_SIZE / 2
                    ) / Constants::TILE_SIZE;

            int r =
                static_cast<int>(
                    pos.y() +
                    Constants::TILE_SIZE / 2
                    ) / Constants::TILE_SIZE;

            if (
                r >= 0 &&
                r < m_map.size() &&
                c >= 0 &&
                c < m_map[0].size()
                )
            {
                if (
                    m_map[r][c] ==
                        Constants::TILE_ORANGE &&
                    allPuzzlesSolved()
                    )
                {
                    generateRandomLevel(
                        m_view->width(),
                        m_view->height()
                        );

                    m_player->setPosition(
                        m_spawnC *
                            Constants::TILE_SIZE,
                        m_spawnR *
                            Constants::TILE_SIZE
                        );

                    m_player->setVelocityX(0.0);
                    m_player->setVelocityY(0.0);
                    m_player->setGrounded(false);
                    m_player->setHp(100);

                    m_lastPlayerHp = 100;
                    playSfx(PlayMusic::Sound::Spawn);
                }
            }
        }
    }

    updateEnemies();
    resolveEnemyMovingPlatforms();

    updateMines();

    updateLasers();

    if (
        m_player &&
        m_player->getHp() <= 0
        )
    {
        respawnPlayer();
    }

    updateBullets();

    updateShield();

    updateGraphics();

    updateHpBars();

    checkPlayerDamageSound();
}


void Game::updateGraphics()
{
    if (
        m_player &&
        m_playerItem &&
        m_view
        )
    {
        m_playerItem->setPos(
            m_player->getPosition()
            );

        updateArrowDirection();

        m_view->centerOn(
            m_playerItem
            );
    }
}