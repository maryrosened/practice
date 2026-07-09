#include "mainwindow.h"
#include <QApplication>
#include <QTextCodec>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // НАСТРОЙКА КОДЕКА ДЛЯ QT 5
    QTextCodec *utfCodec = QTextCodec::codecForName("UTF-8");
    QTextCodec::setCodecForLocale(utfCodec); // Этого метода абсолютно достаточно!

    MainWindow window;
    window.show();

    return QApplication::exec();
}

