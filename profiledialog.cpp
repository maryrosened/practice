#include "profiledialog.h"
#include "ui_profiledialog.h"

ProfileDialog::ProfileDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::ProfileDialog)
    , avatarPath("") // Оставляем ОДНУ переменную для пути
{
    ui->setupUi(this);

    // УБРАЛИ из конструктора вызов storageManager!
    // Теперь окно не читает файлы само при старте.

    // Автоматически выводим аватарку, ЕСЛИ она уже была сохранена ранее
    QPixmap pixmap;
    if (QFile::exists("my_avatar.png") && pixmap.load("my_avatar.png")) {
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

ProfileDialog::~ProfileDialog()
{
    delete ui;
}

// Сеть сеттеров и геттеров для связи с MainWindow
void ProfileDialog::setInitialNickname(const QString &name) {
    ui->username_lineEdit->setText(name);

    ui->username_label->setText(name);
}

void ProfileDialog::setInitialAboutMe(const QString &about) {
    ui->aboutMe_lineEdit->setText(about);
}

QString ProfileDialog::getNickname() const {
    return ui->username_lineEdit->text().trimmed();
}

QString ProfileDialog::getAboutMe() const {
    return ui->aboutMe_lineEdit->text().trimmed();
}

QString ProfileDialog::getAvatarPath() const {
    return avatarPath;
}

// Кнопка выбора фотографии
void ProfileDialog::on_loadPhoto_pushButton_clicked()
{
    QString filePath = QFileDialog::getOpenFileName(this, "Выберите аватарку", "", "Изображения (*.png *.jpg *.jpeg *.bmp)");

    if (!filePath.isEmpty()) {
        QPixmap pixmap(filePath);

        if (!pixmap.isNull()) {
            // Сразу делаем красивый Center Crop при выборе, чтобы пользователь видел итоговый результат!
            QSize targetSize(150, 150);
            QPixmap expandedPixmap = pixmap.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            int xOffset = (expandedPixmap.width() - targetSize.width()) / 2;
            int yOffset = (expandedPixmap.height() - targetSize.height()) / 2;
            QPixmap finalAvatar = expandedPixmap.copy(xOffset, yOffset, targetSize.width(), targetSize.height());

            ui->avatar_label->setPixmap(finalAvatar);
            avatarPath = filePath; // Запоминаем путь в единственную переменную
        }
    }
}

// Кнопка сохранить
void ProfileDialog::on_saveProfile_pushButton_clicked()
{
    if (getNickname().isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Имя не может быть пустым!");
        return;
    }

    if (ProtocolUtils::containsForbiddenChars(getNickname()) ||
        ProtocolUtils::containsForbiddenChars(getAboutMe())) {
        QMessageBox::warning(this, "Ошибка", ProtocolUtils::forbiddenCharsWarning());
        return;
    }

    // Сохраняем картинку, если пользователь выбрал новую
    QPixmap currentPixmap = ui->avatar_label->pixmap(Qt::ReturnByValue);
    if (!currentPixmap.isNull() && !avatarPath.isEmpty()) {
        currentPixmap.save("my_avatar.png", "PNG");
    }

    accept(); // Закрываем окно и возвращаем QDialog::Accepted в MainWindow
}

void ProfileDialog::on_cancelProfile_pushButton_clicked()
{
    reject();
}