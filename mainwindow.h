#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDebug>
#include <QMessageBox>
#include <QListWidgetItem>
#include <QMap>
#include <QHash>
#include <QUuid>
#include <QMenu>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>

#include "profiledialog.h"
#include "createchat.h"
#include "chatstoragemanager.h"
#include "chatnetworkmanager.h"
#include "friendprofile.h"
#include "protocolutils.h"
#include "indicatormanager.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Публичный метод для удаления контакта по UID (вызывается из FriendProfile)
    void deleteFriend(const QString &uid);

private slots:
    // Слоты взаимодействия с графическим интерфейсом UI
    void on_sendMessage_clicked();
    void on_inputMessage_returnPressed();
    void on_profile_clicked();
    void on_contactsList_itemClicked(QListWidgetItem *item);
    void on_addContacts_clicked();
    void on_chatsList_itemClicked(QListWidgetItem *item);
    void on_chat_pushButton_clicked();
    void onProfileReceived(const QString &uid, const QString &name, const QString &aboutMe);
    void showChatContextMenu(const QPoint &pos);
    void showPeerContextMenu(const QPoint &pos);
private:
    // Вспомогательные интерфейсные методы
    void appendToLog(const QString &sender, const QString &message, const QString &avatarPathOrName);
    void applyChatStyle(QListWidgetItem *item, const QString &chatId);

    // Круглая иконка для чата: если есть кэшированная аватарка — берём её;
    // если нет (группы/беседы/друг ещё без фото) — рисуем цветной кружок с
    // первой буквой названия, цвет стабильно зависит от chatId (как в
    // Telegram/WhatsApp), чтобы разные чаты визуально не сливались.
    QIcon circularAvatarIcon(const QString &chatId, const QString &displayName) const;

private:
    Ui::MainWindow *ui;

    // Указатели на менеджеры
    ChatStorageManager *storageManager;
    ChatNetworkManager *networkManager = nullptr;
    IndicatorManager *indicatorManager;

    // Локальные текстовые данные профиля пользователя
    QString myNickname = "";
    QString myAboutMe;
    QString currentChatPeerName;
    QString myAvatarFileName;
    QString myAvatarFullPath;
    QString currentActiveChat;

    // Локальный паспорт приложения
    QByteArray localUniqueId;
};
#endif // MAINWINDOW_H