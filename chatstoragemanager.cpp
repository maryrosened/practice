#include "chatstoragemanager.h"

ChatStorageManager::ChatStorageManager(QObject *parent)
    : QObject{parent}
{
    dbManager = new DatabaseManager(this);
    if (!dbManager->initDatabase()) {
        qDebug() << "Не удалось инициализировать БД";
    }
}

ChatStorageManager::~ChatStorageManager()
{
    // dbManager удалится автоматически как дочерний объект
}


//генерация и запись уникального идентификатора пользователям
QByteArray ChatStorageManager::getPersistentClientId()
{
    return dbManager->getLocalUid();
}


// Метод для записи истории чата
void ChatStorageManager::writeMessageToFile(const QString &chatKey, const QString &sender,
                                            const QString &message, const QString &msgId)
{
    // Извлекаем timestamp из msgId (формат UID_timestamp)
    QString timestamp;
    if (!msgId.isEmpty()) {
        int underscore = msgId.indexOf('_');
        timestamp = (underscore != -1) ? msgId.mid(underscore + 1) : msgId;
    } else {
        // Если msgId нет, ставим текущее время как fallback
        timestamp = QDateTime::currentDateTime().toString("yyyyMMddhhmmsszzz");
    }

    dbManager->insertMessage(chatKey.trimmed(), sender.trimmed(), message, timestamp, msgId);
}

// Метод для записи списка чатов
void ChatStorageManager::saveChatToFile(const QString &uid)
{
    if (uid.isEmpty() || uid == "Grup" || uid == "Группа") return;

    // Для личного чата имя не храним в таблице чатов – будет браться из контактов
    dbManager->insertChat(uid, 0, QString());
}

// специальный метод для создания беседы
void ChatStorageManager::saveGroupChatToFile(const QString &chatName, const QStringList &memberUids)
{
    if (chatName.isEmpty()) return;
    dbManager->saveGroupChat(chatName, memberUids);
}

QStringList ChatStorageManager::getGroupMembers(const QString &chatName)
{
    return dbManager->getGroupMembers(chatName);
}


// Метод для сохранения контакта в файл
void ChatStorageManager::saveContactToFile(const QString &uid, const QString &name, const QString &ip)
{
    dbManager->insertContact(uid, name, ip);
}

bool ChatStorageManager::updateContactName(const QString &uid, const QString &newName)
{
    return dbManager->updateContactName(uid, newName);
}

bool ChatStorageManager::removeContactFromFile(const QString &uid)
{
    return dbManager->removeContact(uid);
}

// Метод для выгрузки из контактов
void ChatStorageManager::loadContacts()
{
    QList<QStringList> contacts = dbManager->loadAllContacts();
    for (const QStringList &row : contacts) {
        if (row.size() >= 3) {
            emit contactLoaded(row[0], row[1], row[2]);
        }
    }
}

void ChatStorageManager::loadChats()
{
    QList<QPair<QString, int>> chats = dbManager->loadAllChats();
    for (const auto &chat : chats) {
        emit chatLoaded(chat.first, chat.second);
    }
}

QList<QPair<QString, QString>> ChatStorageManager::loadHistory(const QString &chatId)
{
    return dbManager->loadMessages(chatId);
}

// профиль текущего пользователя
void ChatStorageManager::loadProfile(QString &nickname, QString &avatarFullPath, QString &avatarFileName, QString &aboutMe)
{
    QStringList profile = dbManager->loadLocalProfile();
    if (profile.size() >= 4) {
        nickname = profile[1];
        avatarFullPath = profile[2];
        QFileInfo fileInfo(avatarFullPath);
        avatarFileName = fileInfo.fileName();
        aboutMe = profile[3];
        qDebug() << "Профиль загружен из БД";
    } else {
        qDebug() << "Профиль в БД не найден, используются пустые значения";
        nickname = "";
        avatarFullPath = "";
        avatarFileName = "";
        aboutMe = "";
    }
}

void ChatStorageManager::saveProfileToFile(const QString &nickname, const QString &avatarPath, const QString &aboutMe)
{
    dbManager->saveLocalProfile(nickname, avatarPath, aboutMe);
}

// Сохраняет или перезаписывает профиль друга по его уникальному UID
void ChatStorageManager::saveFriendProfileData(const QString &uid, const QString &nickname,
                                               const QString &aboutMe)
{
    // Аватарка сохраняется отдельно в cache_profiles/ (делается в ChatNetworkManager)
    dbManager->saveFriendProfile(uid, nickname, aboutMe);
}

QStringList ChatStorageManager::getFriendDataByUid(const QString &uid, QString &outName)
{
    return dbManager->getFriendDataByUid(uid, outName);
}

QStringList ChatStorageManager::getFriendDataByName(const QString &searchName, QString &outUid)
{
    return dbManager->getFriendDataByName(searchName, outUid);
}

QString ChatStorageManager::getMyAboutMe() const
{
    QStringList profile = dbManager->loadLocalProfile();
    if (profile.size() >= 4) {
        return profile[3]; // about_me
    }
    return QString();
}

//закрепленные чаты
bool ChatStorageManager::setChatPinned(const QString &chatId, bool pinned)
{
    return dbManager->setChatPinned(chatId, pinned);
}
bool ChatStorageManager::isChatPinned(const QString &chatId)
{
    return dbManager->isChatPinned(chatId);
}

//удаление чатов
bool ChatStorageManager::removeChat(const QString &chatId)
{
    return dbManager->removeChat(chatId);
}

//ключи шифрования
bool ChatStorageManager::saveSessionKey(const QString &chatId, const QByteArray &key)
{
    return dbManager->saveSessionKey(chatId, key);
}

QByteArray ChatStorageManager::getSessionKey(const QString &chatId)
{
    return dbManager->getSessionKey(chatId);
}

//постоянные ключи
bool ChatStorageManager::saveKxKeyPair(const QByteArray &pub, const QByteArray &priv)
{
    return dbManager->saveKxKeyPair(pub, priv);
}
bool ChatStorageManager::loadKxKeyPair(QByteArray &pub, QByteArray &priv)
{
    return dbManager->loadKxKeyPair(pub, priv);
}

//групповые ключи
bool ChatStorageManager::saveGroupKey(const QString &chatId, const QByteArray &key)
{
    return dbManager->saveGroupKey(chatId, key);
}

QByteArray ChatStorageManager::loadGroupKey(const QString &chatId)
{
    return dbManager->loadGroupKey(chatId);
}
