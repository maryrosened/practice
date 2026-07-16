#ifndef CHATSTORAGEMANAGER_H
#define CHATSTORAGEMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QDebug>
#include <QDir>
#include <QUuid>
#include <QDateTime>

#include "databasemanager.h"

class ChatStorageManager : public QObject
{
    Q_OBJECT
public:
    explicit ChatStorageManager(QObject *parent = nullptr);
    ~ChatStorageManager();

    QStringList getGroupMembers(const QString &chatName);

    // методы для записи данных в txt
    void writeMessageToFile(const QString &chatKey, const QString &sender, const QString &message, const QString &msgId = "");
    void saveChatToFile(const QString &uid);
    void saveContactToFile(const QString &uid, const QString &name, const QString &ip);
    void saveProfileToFile(const QString &nickname, const QString &avatarPath, const QString &aboutMe);

    // метод для загрузки данных
    void loadChats(); // Метод для выгрузки списка чатов с диска
    void loadContacts();
    void loadProfile(QString &nickname, QString &avatarFullPath, QString &avatarFileName, QString &aboutMe);
    void saveGroupChatToFile(const QString &chatName, const QStringList &memberNames);
    QList<QPair<QString, QString>> loadHistory(const QString &chatId);

    void saveFriendProfileData(const QString &uid, const QString &nickname, const QString &aboutMe);
    QStringList getFriendDataByName(const QString &searchName, QString &outUid);

    //генерация и запись уникального идентификатора для каждого пользователя
    QByteArray getPersistentClientId();

    //обновление имени контакта
    bool updateContactName(const QString &uid, const QString &newName);
    QStringList getFriendDataByUid(const QString &uid, QString &outName);
    QString getMyAboutMe() const;

    //удаление контактов
    bool removeContactFromFile(const QString &uid);

    //закрепленные чаты
    bool setChatPinned(const QString &chatId, bool pinned);
    bool isChatPinned(const QString &chatId);

    //удаление чатов
    bool removeChat(const QString &chatId);

    //ключи шифрования
    bool saveSessionKey(const QString &chatId, const QByteArray &key);
    QByteArray getSessionKey(const QString &chatId);

    //постоянные ключи
    bool saveKxKeyPair(const QByteArray &pub, const QByteArray &priv);
    bool loadKxKeyPair(QByteArray &pub, QByteArray &priv);

    //ключи для 3+
    bool saveGroupKey(const QString &chatId, const QByteArray &key);
    QByteArray loadGroupKey(const QString &chatId);

private:
    DatabaseManager *dbManager;

signals:

    // сигнал когда прочитаем файлы
    void contactLoaded(const QString &uid, const QString &name, const QString &ip);
    void chatLoaded(const QString &chatId, int type); // type: 0 - личный (UID), 1 - группа (название)
};

#endif // CHATSTORAGEMANAGER_H
