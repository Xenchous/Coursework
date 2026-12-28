#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QApplication>
#include <QScreen>
#include <QCursor>
#include <QPixmap>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QMouseEvent>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , scene(nullptr)
    , view(nullptr)
    , game(nullptr)
    , menu(nullptr)
    , audio(nullptr)
{
    ui->setupUi(this);

    QScreen* screen = QApplication::primaryScreen();
    const QRect screenGeometry = screen
                                     ? screen->geometry()
                                     : QRect(0, 0, 1280, 720);

    resize(screenGeometry.size());

    scene = new QGraphicsScene(this);
    view = new QGraphicsView(scene, this);
    view->setGeometry(rect());
    view->setFrameShape(QFrame::NoFrame);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    view->setFocusPolicy(Qt::StrongFocus);

    //курсор игры. Путь соответствует prefix /assets в .qrc.
    QPixmap cursorPixmap(":/assets/Resources/Images/Kursor.png");
    QCursor gameCursor;
    const bool hasCursor = !cursorPixmap.isNull();

    if (hasCursor) {
        cursorPixmap = cursorPixmap.scaled(
            32, 32, Qt::KeepAspectRatio, Qt::FastTransformation);
        gameCursor = QCursor(cursorPixmap, 2, 2);
        view->viewport()->setCursor(gameCursor);
    }

    //аудио создаётся сразу, чтобы музыка играла уже в меню,
    //а ползунки в настройках работали до старта игры
    audio = new PlayMusic(this);
    audio->playBackgroundMusic();

    //главное меню лежит поверх вида и закрывает его до старта игры
    menu = new Menu(this);
    menu->setGeometry(rect());
    menu->setVolumes(audio->musicVolume(), audio->soundVolume());

    if (hasCursor)
        menu->setCursor(gameCursor);

    connect(menu, &Menu::musicVolumeChanged,
            audio, &PlayMusic::setMusicVolume);

    connect(menu, &Menu::soundVolumeChanged,
            audio, &PlayMusic::setSoundVolume);

    connect(menu, &Menu::newGameRequested,
            this, &MainWindow::startGame);

    menu->raise();
    menu->show();
    menu->setFocus();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::startGame()
{
    if (game)
        return;

    QScreen* screen = QApplication::primaryScreen();
    const QRect screenGeometry = screen
                                     ? screen->geometry()
                                     : QRect(0, 0, 1280, 720);

    menu->hide();

    game = new Game(this);
    game->init(screenGeometry.width(), screenGeometry.height(), view);
    view->setScene(game->getScene());
    view->setFocus();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    if (view)
        view->setGeometry(rect());

    if (menu)
        menu->setGeometry(rect());
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (game)
        game->handleKeyPress(event);
    QMainWindow::keyPressEvent(event);
}

void MainWindow::keyReleaseEvent(QKeyEvent *event)
{
    if (game)
        game->handleKeyRelease(event);
    QMainWindow::keyReleaseEvent(event);
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (game)
        game->handleMousePress(event);
    QMainWindow::mousePressEvent(event);
}