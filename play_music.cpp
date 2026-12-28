#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "play_music.h"

#include <QFile>
#include <QDir>
#include <QStringList>
#include <QDebug>

#include <string>

PlayMusic::PlayMusic(QObject *parent)
    : QObject(parent)
{
    s_instance = this;

    m_effectsLoaded.fill(false);

    if (!m_tempDir.isValid())
    {
        qWarning() << "Не удалось создать временную папку для звуков.";
        return;
    }

    if (ma_engine_init(nullptr, &m_engine) != MA_SUCCESS)
    {
        qWarning() << "Не удалось запустить аудиодвижок miniaudio.";
        return;
    }

    m_engineReady = true;

    if (ma_sound_group_init(&m_engine, 0, nullptr, &m_musicGroup)
        != MA_SUCCESS)
    {
        qWarning() << "Не удалось создать группу фоновой музыки.";
        return;
    }

    m_musicGroupReady = true;

    if (ma_sound_group_init(&m_engine, 0, nullptr, &m_soundGroup)
        != MA_SUCCESS)
    {
        qWarning() << "Не удалось создать группу звуковых эффектов.";
        return;
    }

    m_soundGroupReady = true;

    m_music1Loaded = loadSound(
        &m_music1,
        "music_1.mp3",
        &m_musicGroup,
        MA_SOUND_FLAG_STREAM
        );

    m_music2Loaded = loadSound(
        &m_music2,
        "music_2.mp3",
        &m_musicGroup,
        MA_SOUND_FLAG_STREAM
        );

    m_walkLoaded = loadSound(
        &m_walk,
        "hodba.mp3",
        &m_soundGroup,
        MA_SOUND_FLAG_DECODE
        );

    if (m_walkLoaded)
        ma_sound_set_looping(&m_walk, MA_TRUE);

    const QStringList effectFiles = {
        "damage.mp3",
        "podbor.mp3",
        "posle_quiz.mp3",
        "postavil.mp3",
        "poyavlenie.mp3",
        "slomal.mp3",
        "udar.mp3",
        "vistrel.mp3",
        "vzriv.mp3",
        "laser.mp3"
    };

    for (int i = 0; i < effectFiles.size(); ++i)
    {
        m_effectsLoaded[i] = loadSound(
            &m_effects[i],
            effectFiles[i],
            &m_soundGroup,
            MA_SOUND_FLAG_DECODE
            );
    }

    ma_sound_group_set_volume(&m_musicGroup, m_musicVolume);
    ma_sound_group_set_volume(&m_soundGroup, m_soundVolume);

    m_musicTimer.setInterval(100);

    connect(
        &m_musicTimer,
        &QTimer::timeout,
        this,
        &PlayMusic::checkMusicEnd
        );

    m_musicTimer.start();

    qDebug() << "Аудиосистема miniaudio инициализирована.";
}

PlayMusic::~PlayMusic()
{
    if (s_instance == this)
        s_instance = nullptr;

    m_musicTimer.stop();

    if (m_engineReady)
    {
        if (m_music1Loaded)
            ma_sound_uninit(&m_music1);

        if (m_music2Loaded)
            ma_sound_uninit(&m_music2);

        if (m_walkLoaded)
            ma_sound_uninit(&m_walk);

        for (size_t i = 0; i < m_effects.size(); ++i)
        {
            if (m_effectsLoaded[i])
                ma_sound_uninit(&m_effects[i]);
        }

        if (m_soundGroupReady)
            ma_sound_group_uninit(&m_soundGroup);

        if (m_musicGroupReady)
            ma_sound_group_uninit(&m_musicGroup);

        ma_engine_uninit(&m_engine);
    }
}

PlayMusic *PlayMusic::instance()
{
    return s_instance;
}

bool PlayMusic::isReady() const
{
    return m_engineReady && m_musicGroupReady && m_soundGroupReady;
}

QString PlayMusic::extractResource(const QString &fileName)
{
    //в resources.qrc префикс /assets, остальные оставлены на всякий случай.
    const QStringList prefixes = {
        ":/assets/Resources/Sounds/",
        ":/new/prefix1/Resources/Sounds/",
        ":/Resources/Sounds/"
    };

    QFile source;

    for (const QString &prefix : prefixes)
    {
        source.setFileName(prefix + fileName);

        if (source.open(QIODevice::ReadOnly))
            break;
    }

    if (!source.isOpen())
    {
        qWarning() << "Не найден звуковой ресурс:" << fileName;
        return QString();
    }

    const QString destination = m_tempDir.filePath(fileName);

    QFile target(destination);

    if (!target.open(QIODevice::WriteOnly))
    {
        qWarning() << "Не удалось создать временный файл:" << destination;
        return QString();
    }

    if (target.write(source.readAll()) < 0)
    {
        qWarning() << "Не удалось записать звуковой файл:" << fileName;
        return QString();
    }

    target.close();

    return destination;
}

bool PlayMusic::loadSound(
    ma_sound *sound,
    const QString &fileName,
    ma_sound_group *group,
    ma_uint32 flags
    )
{
    const QString path = extractResource(fileName);

    if (path.isEmpty())
        return false;

    const std::wstring widePath =
        QDir::toNativeSeparators(path).toStdWString();

    const ma_result result = ma_sound_init_from_file_w(
        &m_engine,
        widePath.c_str(),
        flags,
        group,
        nullptr,
        sound
        );

    if (result != MA_SUCCESS)
    {
        qWarning() << "Не удалось загрузить звук:" << fileName
                   << "Код:" << result;
        return false;
    }

    ma_sound_set_spatialization_enabled(sound, MA_FALSE);

    return true;
}

void PlayMusic::playBackgroundMusic()
{
    if (!isReady() || (!m_music1Loaded && !m_music2Loaded))
        return;

    m_musicEnabled = true;
    m_currentTrack = -1;

    playNextMusic();
}

void PlayMusic::stopBackgroundMusic()
{
    m_musicEnabled = false;

    if (m_music1Loaded)
        ma_sound_stop(&m_music1);

    if (m_music2Loaded)
        ma_sound_stop(&m_music2);
}

void PlayMusic::playNextMusic()
{
    if (!m_musicEnabled)
        return;

    if (m_currentTrack == 0 && m_music1Loaded)
    {
        ma_sound_stop(&m_music1);
        ma_sound_seek_to_pcm_frame(&m_music1, 0);
    }

    if (m_currentTrack == 1 && m_music2Loaded)
    {
        ma_sound_stop(&m_music2);
        ma_sound_seek_to_pcm_frame(&m_music2, 0);
    }

    if (m_currentTrack == -1)
    {
        if (m_music1Loaded)
        {
            m_currentTrack = 0;
            ma_sound_seek_to_pcm_frame(&m_music1, 0);
            ma_sound_start(&m_music1);
            return;
        }

        if (m_music2Loaded)
        {
            m_currentTrack = 1;
            ma_sound_seek_to_pcm_frame(&m_music2, 0);
            ma_sound_start(&m_music2);
            return;
        }

        return;
    }

    if (m_currentTrack == 0 && m_music2Loaded)
    {
        m_currentTrack = 1;
        ma_sound_seek_to_pcm_frame(&m_music2, 0);
        ma_sound_start(&m_music2);
        return;
    }

    if (m_currentTrack == 1 && m_music1Loaded)
    {
        m_currentTrack = 0;
        ma_sound_seek_to_pcm_frame(&m_music1, 0);
        ma_sound_start(&m_music1);
        return;
    }

    if (m_currentTrack == 0 && m_music1Loaded)
    {
        ma_sound_seek_to_pcm_frame(&m_music1, 0);
        ma_sound_start(&m_music1);
    }
    else if (m_currentTrack == 1 && m_music2Loaded)
    {
        ma_sound_seek_to_pcm_frame(&m_music2, 0);
        ma_sound_start(&m_music2);
    }
}

void PlayMusic::checkMusicEnd()
{
    if (!m_musicEnabled)
        return;

    if (m_currentTrack == 0 && m_music1Loaded)
    {
        if (ma_sound_at_end(&m_music1))
            playNextMusic();
    }
    else if (m_currentTrack == 1 && m_music2Loaded)
    {
        if (ma_sound_at_end(&m_music2))
            playNextMusic();
    }
}

void PlayMusic::playSound(Sound sound)
{
    if (!isReady())
        return;

    const size_t index = static_cast<size_t>(sound);

    if (index >= m_effects.size() || !m_effectsLoaded[index])
        return;

    ma_sound_stop(&m_effects[index]);
    ma_sound_seek_to_pcm_frame(&m_effects[index], 0);
    ma_sound_start(&m_effects[index]);
}

void PlayMusic::startWalk()
{
    if (!isReady() || !m_walkLoaded)
        return;

    if (!ma_sound_is_playing(&m_walk))
        ma_sound_start(&m_walk);
}

void PlayMusic::stopWalk()
{
    if (!m_walkLoaded)
        return;

    ma_sound_stop(&m_walk);
    ma_sound_seek_to_pcm_frame(&m_walk, 0);
}

void PlayMusic::setMusicVolume(float volume)
{
    m_musicVolume = qBound(0.0f, volume, 1.0f);

    if (m_musicGroupReady)
        ma_sound_group_set_volume(&m_musicGroup, m_musicVolume);
}

void PlayMusic::setSoundVolume(float volume)
{
    m_soundVolume = qBound(0.0f, volume, 1.0f);

    if (m_soundGroupReady)
        ma_sound_group_set_volume(&m_soundGroup, m_soundVolume);
}