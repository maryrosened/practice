#pragma once
#ifndef FRIENDPROFILE_H
#define FRIENDPROFILE_H

#include <QDialog>
#include <QPixmap>
#include <QFile>

#include "mainwindow.h"

class MainWindow; // предварительное объявление, чтобы избежать циклической зависимости

namespace Ui {
class FriendProfile;
}

class FriendProfile : public QDialog
{
    Q_OBJECT

public:
    // Новый конструктор с UID и указателем на MainWindow
    explicit FriendProfile(const QString &uid, const QString &name,
                           const QString &aboutMe, const QString &avatarPath,
                           MainWindow *mainWindow, QWidget *parent = nullptr);
    ~FriendProfile();

private slots:

    void on_close_pushButton_clicked();

    void on_deleteContact_pushButton_clicked();

private:
    Ui::FriendProfile *ui;

    QString friendUid;      // постоянный идентификатор друга
    MainWindow *mainWindow; // для вызова удаления
};

#endif // FRIENDPROFILE_H
