#ifndef PROFILEDIALOG_H
#define PROFILEDIALOG_H

#include <QDialog>
// Подключаем инструменты Qt для работы с файловым окном и изображениями
#include <QFileDialog>
#include <QPixmap>
#include <QDebug>
#include <QMessageBox>

#include "chatstoragemanager.h"
#include "protocolutils.h"

namespace Ui {
class ProfileDialog;
}

class ProfileDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProfileDialog(QWidget *parent = nullptr);
    ~ProfileDialog();
    // Эти функции будут вызываться из MainWindow, чтобы забрать данные
    QString getNickname() const;   // Вернет никнейм из текстового поля
    QString getAvatarPath() const; // Вернет путь к файлу аватарки
    void setInitialNickname(const QString &name);

    void setInitialAboutMe(const QString &about); // Сеттер: подставит текст при открытии
    QString getAboutMe() const;                   // Геттер: вернет текст при сохранении



private slots:
    void on_loadPhoto_pushButton_clicked();

    void on_saveProfile_pushButton_clicked();

    void on_cancelProfile_pushButton_clicked();

private:
    Ui::ProfileDialog *ui;

    ChatStorageManager *storageManager;

    // Переменная для хранения пути к выбранному файлу изображения
    QString avatarPath;
    QString temporaryAvatarPath;
};

#endif // PROFILEDIALOG_H
