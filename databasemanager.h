#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QStringList>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QUuid>

class DatabaseManager : public QObject
{
    Q_OBJECT
public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager();

    bool initDatabase(); // открыть/создать БД, создать таблицы

    // Контакты
    bool insertContact(const QString &uid, const QString &name, const QString &ip);
    bool updateContactName(const QString &uid, const QString &newName);
    bool removeContact(const QString &uid);
    QList<QStringList> loadAllContacts(); // возвращает список [uid, name, ip]

    // Чаты
    bool insertChat(const QString &chatId, int type, const QString &displayName);
    bool removeChat(const QString &chatId);
    QList<QPair<QString, int>> loadAllChats(); // chatId, type
    QString getChatDisplayName(const QString &chatId);

    // Групповые чаты
    bool saveGroupChat(const QString &chatName, const QStringList &memberUids);
    QStringList getGroupMembers(const QString &chatName);
    bool removeGroupChat(const QString &chatName); // если нужно удалить

    // Сообщения
    bool insertMessage(const QString &chatId, const QString &sender, const QString &text, const QString &timestamp, const QString &msgId);
    QList<QPair<QString, QString>> loadMessages(const QString &chatId); // список (timestamp, "sender:text")

    // Профили друзей
    bool saveFriendProfile(const QString &uid, const QString &name, const QString &aboutMe);
    QStringList getFriendDataByUid(const QString &uid, QString &outName);
    QStringList getFriendDataByName(const QString &searchName, QString &outUid);

    // Локальный профиль (текущий пользователь)
    QByteArray getLocalUid();
    bool saveLocalProfile(const QString &nickname, const QString &avatarPath, const QString &aboutMe);
    QStringList loadLocalProfile(); // возвращает {uid, nickname, avatarPath, aboutMe}

    //закрепление открепление чата
    bool setChatPinned(const QString &chatId, bool pinned);
    bool isChatPinned(const QString &chatId);

    // Ключи сессий (по chatId — UID собеседника)
    bool saveSessionKey(const QString &chatId, const QByteArray &key);
    QByteArray getSessionKey(const QString &chatId); // пустой массив, если ключа ещё нет

    //постоянные ключи
    bool saveKxKeyPair(const QByteArray &pub, const QByteArray &priv);
    bool loadKxKeyPair(QByteArray &pub, QByteArray &priv); // false, если ещё не сохранена

    //групповые ключи
    bool saveGroupKey(const QString &chatId, const QByteArray &key);
    QByteArray loadGroupKey(const QString &chatId);

private:
    QSqlDatabase db;
    bool createTables();
};

#endif // DATABASEMANAGER_H