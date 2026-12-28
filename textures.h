#ifndef TEXTURES_H
#define TEXTURES_H

#include <QMap>
#include <QString>
#include <QPixmap>

class Textures {
public:
    static Textures& instance();

    void loadTextures();
    QPixmap getTexture(const QString& name) const;

private:
    Textures() = default;
    ~Textures() = default;
    Textures(const Textures&) = delete;
    Textures& operator=(const Textures&) = delete;

    QMap<QString, QPixmap> m_textures;
};

#endif