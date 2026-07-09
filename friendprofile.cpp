#include "friendprofile.h"
#include "ui_friendprofile.h"

FriendProfile::FriendProfile(const QString &uid, const QString &name,
                             const QString &aboutMe, const QString &avatarPath,
                             MainWindow *mainWindow, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::FriendProfile)
    , friendUid(uid)                // сохраняем UID
    , mainWindow(mainWindow)        // сохраняем указатель
{
    ui->setupUi(this);
    setWindowTitle("Профиль пользователя " + name);

    // Заполняем текстовые данные
    ui->name_label->setText(name);
    ui->about_label->setText(aboutMe);

    // Проверяем, существует ли файл аватарки в кэше
    QPixmap pixmap;
    if (QFile::exists(avatarPath) && pixmap.load(avatarPath)) {
        // Делаем ваше фирменное Center Crop масштабирование (150x150)
        QSize targetSize(150, 150);
        QPixmap expandedPixmap = pixmap.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        int xOffset = (expandedPixmap.width() - targetSize.width()) / 2;
        int yOffset = (expandedPixmap.height() - targetSize.height()) / 2;
        QPixmap finalAvatar = expandedPixmap.copy(xOffset, yOffset, targetSize.width(), targetSize.height());

        ui->avatar_label->setPixmap(finalAvatar);
    } else {
        ui->avatar_label->setText("Нет фото");
        ui->avatar_label->setAlignment(Qt::AlignCenter);
        ui->avatar_label->setStyleSheet("border: 1px solid gray;");
    }
}

FriendProfile::~FriendProfile()
{
    delete ui;
}

void FriendProfile::on_close_pushButton_clicked()
{
    accept(); // Закрываем окошко профиля друга
}

//удаления из друзей
void FriendProfile::on_deleteContact_pushButton_clicked()
{
    if (mainWindow) {
        mainWindow->deleteFriend(friendUid); // вызываем удаление по UID
    }
    accept(); // закрываем диалог
}

