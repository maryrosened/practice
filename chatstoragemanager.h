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

class ChatStorageManager : public QObject
{
    Q_OBJECT
public:
    explicit ChatStorageManager(QObject *parent = nullptr);

    QStringList getGroupMembers(const QString &chatName);

    // методы для записи данных в txt
    void writeMessageToFile(const QString &chatKey, const QString &sender, const QString &message);
    void saveChatToFile(const QString &chatName);
    void saveContactToFile(const QString &uid, const QString &name, const QString &ip);
    void saveProfileToFile(const QString &nickname, const QString &avatarPath, const QString &aboutMe);

    // метод для загрузки данных
    void loadChats(); // Метод для выгрузки списка чатов с диска
    void loadContacts();
    void loadProfile(QString &nickname, QString &avatarFullPath, QString &avatarFileName, QString &aboutMe);
    void saveGroupChatToFile(const QString &chatName, const QStringList &memberNames);

    void saveFriendProfileData(const QString &uid, const QString &nickname, const QString &aboutMe);
    QStringList getFriendDataByName(const QString &searchName, QString &outUid);

    //генерация и запись уникального идентификатора для каждого пользователя
    QByteArray getPersistentClientId();


signals:

    // сигнал когда прочитаем файлы
    void contactLoaded(const QString &uid, const QString &name, const QString &ip);
    void chatLoaded(const QString &chatName);
};

#endif // CHATSTORAGEMANAGER_H
