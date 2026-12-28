#include "menu.h"
#include "play_music.h"
#include <QScrollArea>
#include <QPainter>
#include <QKeyEvent>
#include <QStackedLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QFrame>
#include <QGuiApplication>
#include <QScreen>
#include <QGraphicsDropShadowEffect>
#include <QSignalBlocker>

namespace
{
const QString kGameTitle = QStringLiteral("ПОДЗЕМЕЛЬЕ_ГОЛОВОЛОМОК");

//текстура задней стены из игры
const QString kBackgroundPath =
    QStringLiteral(":/assets/Resources/Images/Wall.png");

const QColor kGold(240, 200, 80);
const QColor kWhite(240, 240, 250);

//шрифт без сглаживания: буквы получаются "квадратными", как в пиксель-арте.
QFont pixelFont(int pixelSize, bool bold = true)
{
    QFont font(QStringLiteral("Courier New"));
    font.setStyleHint(QFont::Monospace);
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    font.setStyleStrategy(QFont::NoAntialias);
    return font;
}

QLabel *makeLabel(
    QWidget *parent,
    const QString &text,
    int pixelSize,
    const QColor &color,
    Qt::Alignment alignment
    )
{
    auto *label = new QLabel(text, parent);
    label->setFont(pixelFont(pixelSize));
    label->setAlignment(alignment);

    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, color);
    label->setPalette(palette);

    return label;
}
}

PixelButton::PixelButton(const QString &text, QWidget *parent)
    : QPushButton(text, parent)
{
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::NoFocus);
}

void PixelButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);

    //размер одного пикселя рамки.
    const int s = qMax(3, height() / 16);

    const bool pressed = isDown();
    const bool hovered = underMouse();

    QColor base(86, 86, 124);

    if (pressed)
        base = QColor(60, 60, 92);
    else if (hovered)
        base = QColor(122, 122, 170);

    const QColor light = base.lighter(150);
    const QColor dark = base.darker(190);
    const QColor outline(0, 0, 0);

    const QRect r = rect();

    p.fillRect(r.adjusted(s, 0, -s, 0), outline);
    p.fillRect(r.adjusted(0, s, 0, -s), outline);

    //заливка
    const QRect in = r.adjusted(s, s, -s, -s);
    p.fillRect(in.adjusted(s, 0, -s, 0), base);
    p.fillRect(in.adjusted(0, s, 0, -s), base);

    if (!pressed)
    {
        p.fillRect(in.left() + s, in.top(),
                   in.width() - 2 * s, s, light);

        p.fillRect(in.left(), in.top() + s,
                   s, in.height() - 2 * s, light);

        p.fillRect(in.left() + s, in.top() + in.height() - s,
                   in.width() - 2 * s, s, dark);

        p.fillRect(in.left() + in.width() - s, in.top() + s,
                   s, in.height() - 2 * s, dark);
    }

    p.setFont(font());

    QRect textRect = in;

    if (pressed)
        textRect.translate(s / 2, s / 2);

    const int shadowShift = qMax(2, s / 2);

    p.setPen(Qt::black);
    p.drawText(textRect.translated(shadowShift, shadowShift),
               Qt::AlignCenter, text());

    p.setPen(hovered ? QColor(255, 230, 120) : kWhite);
    p.drawText(textRect, Qt::AlignCenter, text());
}

//меню

Menu::Menu(QWidget *parent)
    : QWidget(parent)
    , m_background(kBackgroundPath)
{
    //размеры под разрешение экрана (за базу 1080p).
    const QScreen *screen = QGuiApplication::primaryScreen();
    const qreal screenHeight = screen ? screen->geometry().height() : 1080;
    m_scale = qBound(0.7, screenHeight / 1080.0, 1.6);

    setFocusPolicy(Qt::StrongFocus);

    m_pages = new QStackedLayout(this);
    m_pages->addWidget(buildMainPage());
    m_pages->addWidget(buildSettingsPage());
    m_pages->addWidget(buildInfoPage());

    setVolumes(0.35f, 0.65f);
    showPage(MainPage);
}

int Menu::px(int value) const
{
    return qRound(value * m_scale);
}

QFrame *Menu::createPanel(QWidget *parent)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName(QStringLiteral("panel"));
    panel->setFixedWidth(px(920));

    panel->setStyleSheet(QString(
                             "QFrame#panel {"
                             " background-color: rgba(18, 18, 30, 225);"
                             " border-style: solid;"
                             " border-width: %1px;"
                             " border-color: #7070a0 #000000 #000000 #7070a0;"
                             "}").arg(px(6)));

    return panel;
}

PixelButton *Menu::createButton(const QString &text, QWidget *parent)
{
    auto *button = new PixelButton(text, parent);
    button->setFont(pixelFont(px(30)));
    button->setFixedSize(px(440), px(76));
    return button;
}

QSlider *Menu::createSlider(QWidget *parent)
{
    auto *slider = new QSlider(Qt::Horizontal, parent);
    slider->setRange(0, 100);
    slider->setSingleStep(5);
    slider->setPageStep(10);
    slider->setFixedHeight(px(48));

    slider->setStyleSheet(QString(
                              "QSlider::groove:horizontal {"
                              " height: %1px; background: #14141f;"
                              " border: %2px solid #000000; }"
                              "QSlider::sub-page:horizontal { background: #d9a93a; }"
                              "QSlider::add-page:horizontal { background: #14141f; }"
                              "QSlider::handle:horizontal {"
                              " width: %3px; margin: -%4px 0;"
                              " background: #e6e6f0; border: %2px solid #000000; }")
                              .arg(px(14))
                              .arg(px(4))
                              .arg(px(22))
                              .arg(px(12)));

    return slider;
}

//главная страница

QWidget *Menu::buildMainPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(px(24));

    auto *title = makeLabel(
        page, kGameTitle, px(84), kGold, Qt::AlignCenter);

    auto *shadow = new QGraphicsDropShadowEffect(title);
    shadow->setBlurRadius(0);
    shadow->setOffset(px(6), px(6));
    shadow->setColor(Qt::black);
    title->setGraphicsEffect(shadow);

    PixelButton *newGame = createButton(QStringLiteral("НОВАЯ ИГРА"), page);
    PixelButton *settings = createButton(QStringLiteral("НАСТРОЙКИ"), page);
    PixelButton *info = createButton(QStringLiteral("ИНФО"), page);

    layout->addStretch(2);
    layout->addWidget(title, 0, Qt::AlignHCenter);
    layout->addSpacing(px(40));
    layout->addWidget(newGame, 0, Qt::AlignHCenter);
    layout->addWidget(settings, 0, Qt::AlignHCenter);
    layout->addWidget(info, 0, Qt::AlignHCenter);
    layout->addStretch(3);

    connect(newGame, &QPushButton::clicked,
            this, &Menu::newGameRequested);

    connect(settings, &QPushButton::clicked,
            this, [this]() { showPage(SettingsPage); });

    connect(info, &QPushButton::clicked,
            this, [this]() { showPage(InfoPage); });

    return page;
}

//настройки

QWidget *Menu::buildSettingsPage()
{
    auto *page = new QWidget(this);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 0, 0, 0);

    QFrame *panel = createPanel(page);

    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(px(40), px(30), px(40), px(36));
    panelLayout->setSpacing(px(28));

    panelLayout->addWidget(makeLabel(
        panel, QStringLiteral("НАСТРОЙКИ"),
        px(52), kGold, Qt::AlignCenter));

    auto addRow = [&](const QString &name,
                      QSlider *&slider,
                      QLabel *&valueLabel)
    {
        auto *row = new QHBoxLayout();
        row->setSpacing(px(20));

        auto *nameLabel = makeLabel(
            panel, name, px(30), kWhite,
            Qt::AlignLeft | Qt::AlignVCenter);
        nameLabel->setFixedWidth(px(220));

        slider = createSlider(panel);

        valueLabel = makeLabel(
            panel, QStringLiteral("0%"), px(30), kWhite,
            Qt::AlignRight | Qt::AlignVCenter);
        valueLabel->setFixedWidth(px(110));

        row->addWidget(nameLabel);
        row->addWidget(slider, 1);
        row->addWidget(valueLabel);

        panelLayout->addLayout(row);
    };

    addRow(QStringLiteral("МУЗЫКА"), m_musicSlider, m_musicValue);
    addRow(QStringLiteral("ЗВУКИ"), m_soundSlider, m_soundValue);

    PixelButton *back = createButton(QStringLiteral("НАЗАД"), panel);
    panelLayout->addSpacing(px(10));
    panelLayout->addWidget(back, 0, Qt::AlignHCenter);

    pageLayout->addStretch(1);
    pageLayout->addWidget(panel, 0, Qt::AlignHCenter);
    pageLayout->addStretch(1);

    connect(m_musicSlider, &QSlider::valueChanged,
            this, [this](int value)
            {
                m_musicValue->setText(QString::number(value) + "%");
                emit musicVolumeChanged(value / 100.0f);
            });

    connect(m_soundSlider, &QSlider::valueChanged,
            this, [this](int value)
            {
                m_soundValue->setText(QString::number(value) + "%");
                emit soundVolumeChanged(value / 100.0f);
            });

    //когда отпустили ползунок звуков, проигрываем пример на новой громкости.
    connect(m_soundSlider, &QSlider::sliderReleased,
            this, []() { playSfx(PlayMusic::Sound::Pickup); });

    connect(back, &QPushButton::clicked,
            this, [this]() { showPage(MainPage); });

    return page;
}

//информация

QWidget *Menu::buildInfoPage()
{
    auto *page = new QWidget(this);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 0, 0, 0);

    QFrame *panel = createPanel(page);

    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(px(40), px(30), px(40), px(36));
    panelLayout->setSpacing(px(24));

    panelLayout->addWidget(makeLabel(
        panel, QStringLiteral("ИНФО"),
        px(52), kGold, Qt::AlignCenter));

    const QString text = QStringLiteral(
        "Тема: Разработка 2D платформенной игры с головоломками "
        "на языке C++ с использованием Qt.\n"
        "Цель: Создать интерактивную 2D-игру, в которой игрок "
        "проходит уровни, преодолевает препятствия и решает "
        "головоломки для достижения конечной цели.\n"
        "Задачи: Разработать игровое управление, создать уровни, "
        "реализовать систему головоломок, препятствий, ловушек, "
        "здоровья и взаимодействия с игровыми объектами.\n"
        "Актуальность: Разработка игр позволяет применять знания "
        "программирования, логики, алгоритмов и графических интерфейсов "
        "на практике, создавая интерактивные программные продукты.\n"
        "Объект исследования: Процесс разработки компьютерных игр.\n"
        "Предмет исследования: Методы и средства разработки "
        "2D-платформенной игры с головоломками средствами C++ и Qt."
        );

    QScrollArea *scroll = new QScrollArea(panel);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    QLabel *body = makeLabel(
        panel, text, px(22), kWhite, Qt::AlignLeft | Qt::AlignTop);
    body->setWordWrap(true);
    body->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    scroll->setWidget(body);

    PixelButton *back = createButton(QStringLiteral("НАЗАД"), panel);

    panelLayout->addWidget(scroll, 1);
    panelLayout->addSpacing(px(10));
    panelLayout->addWidget(back, 0, Qt::AlignHCenter);

    pageLayout->addStretch(1);
    pageLayout->addWidget(panel, 0, Qt::AlignHCenter);
    pageLayout->addStretch(1);

    connect(back, &QPushButton::clicked,
            this, [this]() { showPage(MainPage); });

    return page;
}


void Menu::setVolumes(float music, float sound)
{
    const int musicValue = qRound(qBound(0.0f, music, 1.0f) * 100);
    const int soundValue = qRound(qBound(0.0f, sound, 1.0f) * 100);

    {
        const QSignalBlocker blockMusic(m_musicSlider);
        const QSignalBlocker blockSound(m_soundSlider);

        m_musicSlider->setValue(musicValue);
        m_soundSlider->setValue(soundValue);
    }

    m_musicValue->setText(QString::number(musicValue) + "%");
    m_soundValue->setText(QString::number(soundValue) + "%");
}

void Menu::showPage(Page page)
{
    m_pages->setCurrentIndex(page);
    setFocus();
}

void Menu::paintEvent(QPaintEvent *)
{
    QPainter painter(this);

    if (!m_background.isNull())
        painter.drawTiledPixmap(rect(), m_background);
    else
        painter.fillRect(rect(), QColor(35, 35, 48));

    painter.fillRect(rect(), QColor(0, 0, 0, 150));
}

void Menu::keyPressEvent(QKeyEvent *event)
{
    //Esc возвращает из настроек/инфо в главное меню.
    if (event->key() == Qt::Key_Escape && m_pages->currentIndex() != MainPage)
    {
        showPage(MainPage);
        return;
    }

    QWidget::keyPressEvent(event);
}

void Menu::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    setFocus();
}