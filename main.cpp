#include "mainwindow.h"
#include <QApplication>
#include <QTextCodec>
#include <QFile>
#include <sodium.h>
#include "keyexchange.h"
#include "encryptor/mycrypto.hpp"
#include "encryptor/Kuznyechik.hpp"
#include "kuznyechikwrapper.h"

int main(int argc, char *argv[])
{

    QApplication a(argc, argv);

    a.setWindowIcon(QIcon(":/icon.jpg"));

    QFile styleFile(":/style.qss");   // двоеточие = "искать в ресурсах", а не на диске
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        a.setStyleSheet(styleFile.readAll());
        styleFile.close();
    }

    // НАСТРОЙКА КОДЕКА ДЛЯ QT 5
    QTextCodec *utfCodec = QTextCodec::codecForName("UTF-8");
    QTextCodec::setCodecForLocale(utfCodec);

    MainWindow window;
    window.show();

    return QApplication::exec();
}

