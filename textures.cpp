
#include "textures.h"
#include "constants.h"

#include <QPainter>
#include <QColor>
#include <QDebug>
#include <QImage>
#include <QQueue>
#include <QPoint>
#include <QtGlobal>

static QPixmap removeBackground(const QPixmap& source)
{
    if (source.isNull())
        return source;

    QImage image = source.toImage().convertToFormat(
        QImage::Format_ARGB32
        );

    const int width = image.width();
    const int height = image.height();

    if (width <= 0 || height <= 0)
        return source;
    const QColor background = image.pixelColor(0, 0);

    const int tolerance = 35;
    const int toleranceSquared = tolerance * tolerance * 3;

    auto isBackground = [&](int x, int y) -> bool
    {
        const QColor pixel = image.pixelColor(x, y);

        if (pixel.alpha() == 0)
            return true;

        const int dr = pixel.red() - background.red();
        const int dg = pixel.green() - background.green();
        const int db = pixel.blue() - background.blue();

        return dr * dr + dg * dg + db * db
               <= toleranceSquared;
    };

    QImage visited(width, height, QImage::Format_Grayscale8);
    visited.fill(0);

    QQueue<QPoint> queue;

    auto addPoint = [&](int x, int y)
    {
        if (x < 0 || y < 0 || x >= width || y >= height)
            return;

        uchar* row = visited.scanLine(y);

        if (row[x] != 0)
            return;

        row[x] = 255;

        if (isBackground(x, y))
            queue.enqueue(QPoint(x, y));
    };
    for (int x = 0; x < width; ++x) {
        addPoint(x, 0);
        addPoint(x, height - 1);
    }

    for (int y = 0; y < height; ++y) {
        addPoint(0, y);
        addPoint(width - 1, y);
    }
    while (!queue.isEmpty()) {
        const QPoint point = queue.dequeue();

        image.setPixelColor(
            point.x(),
            point.y(),
            QColor(0, 0, 0, 0)
            );

        addPoint(point.x() - 1, point.y());
        addPoint(point.x() + 1, point.y());
        addPoint(point.x(), point.y() - 1);
        addPoint(point.x(), point.y() + 1);
    }

    return QPixmap::fromImage(image);
}

Textures& Textures::instance()
{
    static Textures inst;
    return inst;
}

//загрузка текстур

void Textures::loadTextures()
{
    const int sz = Constants::TILE_SIZE;

    auto loadImage = [](const QString& name) -> QPixmap
    {
        const QString path =
            QString(":/assets/Resources/Images/%1.png").arg(name);

        QPixmap pixmap(path);

        if (pixmap.isNull()) {
            qWarning() << "[Textures] НЕ НАЙДЕНО:" << path;
        } else {
            qDebug() << "[Textures] Загружено:" << path;
        }

        return pixmap;
    };


    auto addTexture = [&](const QString& key,
                          const QString& filename,
                          const QColor& fallback)
    {
        QPixmap pixmap = loadImage(filename);

        if (pixmap.isNull()) {
            pixmap = QPixmap(sz, sz);
            pixmap.fill(fallback);
        } else {
            pixmap = pixmap.scaled(
                sz, sz,
                Qt::IgnoreAspectRatio,
                Qt::FastTransformation
                );
        }

        m_textures.insert(key, pixmap);
    };

    //игрок

    QPixmap player = loadImage("GG");

    if (!player.isNull()) {
        m_textures["player"] = player.scaled(
            sz, sz,
            Qt::KeepAspectRatio,
            Qt::FastTransformation
            );
    } else {
        QPixmap fallback(sz, sz);
        fallback.fill(Qt::blue);
        m_textures["player"] = fallback;
    }

    //обычные блоки

    addTexture(
        "wall",
        "Block",
        QColor(120, 120, 120)
        );

    //хрупкие блоки

    addTexture(
        "fragile_wall",
        "Crack_Block",
        QColor(170, 170, 170)
        );

    //враги

    addTexture(
        "enemy",
        "Ghost",
        QColor(255, 80, 170)
        );

    //патроны

    QPixmap ammo = removeBackground(loadImage("Ammos"));

    if (!ammo.isNull()) {
        m_textures["ammo"] = ammo.scaled(
            sz, sz,
            Qt::KeepAspectRatio,
            Qt::FastTransformation
            );
    } else {
        QPixmap fallback(sz, sz);
        fallback.fill(QColor(100, 100, 100));
        m_textures["ammo"] = fallback;
    }

    //подвижные платформы/блоки

    addTexture(
        "blue_block",
        "Platform",
        QColor(0, 200, 255)
        );

    //отдельный ключ для подвижных платформ
    QPixmap platform = loadImage("Platform");

    if (!platform.isNull()) {
        m_textures["moving_platform"] = platform.scaled(
            sz, sz,
            Qt::IgnoreAspectRatio,
            Qt::FastTransformation
            );
    } else {
        m_textures["moving_platform"] = m_textures["blue_block"];
    }

    //лазер

    addTexture(
        "laser",
        "Laser",
        QColor(220, 40, 40)
        );

    //мины

    QPixmap mine = removeBackground(loadImage("Mine"));

    if (!mine.isNull()) {
        m_textures["mine"] = mine.scaled(
            sz, sz,
            Qt::KeepAspectRatio,
            Qt::FastTransformation
            );
    } else {
        QPixmap fallback(sz, sz);
        fallback.fill(QColor(70, 70, 70));
        m_textures["mine"] = fallback;
    }

    //лечение

    addTexture(
        "heal",
        "Heal",
        QColor(0, 200, 0)
        );

    //фоновая каменная стена

    QPixmap background = loadImage("Wall");

    if (!background.isNull()) {
        m_textures["background"] = background;
    } else {
        qWarning() << "[Textures] Не удалось загрузить Wall.png";
    }

    QPixmap empty(sz, sz);
    empty.fill(Qt::black);
    m_textures["empty"] = empty;

    QPixmap violet(sz, sz * 2);
    violet.fill(QColor(138, 43, 225));
    m_textures["violet"] = violet;

    QPixmap orange(sz, sz * 2);
    orange.fill(QColor(255, 165, 0));
    m_textures["orange"] = orange;

    //сердце здоровья

    QPixmap heart = loadImage("player_heart");

    if (!heart.isNull()) {
        m_textures["player_heart"] = heart.scaled(
            36, 36,
            Qt::KeepAspectRatio,
            Qt::FastTransformation
            );
    } else {
        QPixmap fallback(36, 36);
        fallback.fill(Qt::transparent);

        QPainter painter(&fallback);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::red);

        painter.drawRect(7, 7, 9, 9);
        painter.drawRect(20, 7, 9, 9);
        painter.drawRect(5, 13, 26, 9);
        painter.drawRect(9, 22, 18, 7);
        painter.drawRect(13, 29, 10, 4);

        m_textures["player_heart"] = fallback;
    }

    //курсор

    QPixmap cursor = loadImage("Kursor");

    if (!cursor.isNull()) {
        m_textures["cursor"] = cursor.scaled(
            32, 32,
            Qt::KeepAspectRatio,
            Qt::FastTransformation
            );
    }

    qDebug() << "[Textures] Все текстуры загружены.";
}

QPixmap Textures::getTexture(const QString& name) const
{
    return m_textures.value(name, QPixmap());
}
