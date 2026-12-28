#include <QApplication>
#include <QMainWindow>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    MainWindow window;
    window.setWindowFlags(window.windowFlags() | Qt::FramelessWindowHint);
    window.showFullScreen();

    return app.exec();
}
