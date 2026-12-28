#ifndef PLAY_MUSIC_H
#define PLAY_MUSIC_H

#include <QObject>
#include <QTemporaryDir>
#include <QTimer>
#include <QString>

#include <array>

#include "miniaudio.h"

class PlayMusic : public QObject
{
    Q_OBJECT

public:
    enum class Sound
    {
        Damage,
        Pickup,
        PuzzleSuccess,
        PlacePlatform,
        Spawn,
        Break,
        FallImpact,
        Shoot,
        Explosion,
        Laser,
        Count
    };

    explicit PlayMusic(QObject *parent = nullptr);
    ~PlayMusic() override;

    static PlayMusic *instance();

    bool isReady() const;

    void playBackgroundMusic();
    void stopBackgroundMusic();

    void playSound(Sound sound);

    void startWalk();
    void stopWalk();

    void setMusicVolume(float volume);
    void setSoundVolume(float volume);

    float musicVolume() const { return m_musicVolume; }
    float soundVolume() const { return m_soundVolume; }

private:
    static inline PlayMusic *s_instance = nullptr;

    ma_engine m_engine{};
    ma_sound_group m_musicGroup{};
    ma_sound_group m_soundGroup{};

    ma_sound m_music1{};
    ma_sound m_music2{};
    ma_sound m_walk{};

    std::array<ma_sound, static_cast<size_t>(Sound::Count)> m_effects{};
    std::array<bool, static_cast<size_t>(Sound::Count)> m_effectsLoaded{};

    QTemporaryDir m_tempDir;
    QTimer m_musicTimer;

    bool m_engineReady = false;
    bool m_musicGroupReady = false;
    bool m_soundGroupReady = false;
    bool m_music1Loaded = false;
    bool m_music2Loaded = false;
    bool m_walkLoaded = false;

    bool m_musicEnabled = false;
    int m_currentTrack = 0;

    float m_musicVolume = 0.35f;
    float m_soundVolume = 0.65f;

    QString extractResource(const QString &fileName);

    bool loadSound(
        ma_sound *sound,
        const QString &fileName,
        ma_sound_group *group,
        ma_uint32 flags
        );

    void playNextMusic();
    void checkMusicEnd();
};

//функция для вызова звука из любого места проекта
inline void playSfx(PlayMusic::Sound sound)
{
    if (PlayMusic *audio = PlayMusic::instance())
        audio->playSound(sound);
}

#endif