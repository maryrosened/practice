#include "mainwindow.h"
#include <QApplication>
#include <QTextCodec>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // НАСТРОЙКА КОДЕКА ДЛЯ QT 5
    QTextCodec *utfCodec = QTextCodec::codecForName("UTF-8");
    QTextCodec::setCodecForLocale(utfCodec); // Этого метода абсолютно достаточно!

    MainWindow *window2 = new MainWindow();
    window2->setWindowTitle(QString::fromUtf8("Чат — Окно 2")); // Явно оборачиваем в UTF-8
    window2->move(700, 100);
    window2->show();

    return QApplication::exec();
}

