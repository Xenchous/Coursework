#ifndef MENU_H
#define MENU_H

#include <QWidget>
#include <QPixmap>
#include <QPushButton>

class QStackedLayout;
class QSlider;
class QLabel;
class QFrame;

//пиксельная кнопочка

class PixelButton : public QPushButton
{
public:
    explicit PixelButton(const QString &text, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

//главное меню (новая игра / настройки / инфо)

class Menu : public QWidget
{
    Q_OBJECT

public:
    explicit Menu(QWidget *parent = nullptr);

    void setVolumes(float music, float sound);

signals:
    void newGameRequested();
    void musicVolumeChanged(float volume);
    void soundVolumeChanged(float volume);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    enum Page
    {
        MainPage = 0,
        SettingsPage = 1,
        InfoPage = 2
    };

    QWidget *buildMainPage();
    QWidget *buildSettingsPage();
    QWidget *buildInfoPage();

    QFrame *createPanel(QWidget *parent);
    PixelButton *createButton(const QString &text, QWidget *parent);
    QSlider *createSlider(QWidget *parent);

    void showPage(Page page);

    int px(int value) const;

    QPixmap m_background;
    QStackedLayout *m_pages = nullptr;

    QSlider *m_musicSlider = nullptr;
    QSlider *m_soundSlider = nullptr;
    QLabel *m_musicValue = nullptr;
    QLabel *m_soundValue = nullptr;

    qreal m_scale = 1.0;
};

#endif