#ifndef FRIENDPROFILE_H
#define FRIENDPROFILE_H

#pragma once

#include <QDialog>
#include <QPixmap>
#include <QFile>

namespace Ui {
class FriendProfile;
}

class FriendProfile : public QDialog
{
    Q_OBJECT

public:
    // Конструктор сразу принимает имя, статус и путь к аватару из кэша
    explicit FriendProfile(const QString &name, const QString &aboutMe, const QString &avatarPath, QWidget *parent = nullptr);
    ~FriendProfile();

private slots:

    void on_close_pushButton_clicked();

    void on_deleteContact_pushButton_clicked();

private:
    Ui::FriendProfile *ui;
};

#endif // FRIENDPROFILE_H
