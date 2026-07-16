#include "databasemanager.h"

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
{
    // Инициализируем драйвер SQLite
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName("chat.db");
}

DatabaseManager::~DatabaseManager()
{
    if (db.isOpen())
        db.close();
}

bool DatabaseManager::initDatabase()
{
    if (!db.open()) {
        qDebug() << "Ошибка открытия БД:" << db.lastError().text();
        return false;
    }

    if (!createTables()) {
        qDebug() << "Ошибка создания таблиц";
        return false;
    }

    return true;
}

bool DatabaseManager::createTables()
{
    QSqlQuery query(db);
    bool ok = true;

    // Таблица контактов
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS contacts ("
        "uid TEXT PRIMARY KEY,"
        "name TEXT NOT NULL,"
        "ip TEXT)"
        );

    // Таблица чатов + закрепление
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS chats ("
        "id TEXT PRIMARY KEY,"
        "type INTEGER NOT NULL,"
        "display_name TEXT,"
        "pinned INTEGER DEFAULT 0)"
        );

    // Таблица групповых чатов (для хранения участников)
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS group_members ("
        "chat_id TEXT NOT NULL,"
        "member_uid TEXT NOT NULL,"
        "PRIMARY KEY (chat_id, member_uid),"
        "FOREIGN KEY(chat_id) REFERENCES chats(id))"
        );

    // Таблица сообщений
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS messages ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "chat_id TEXT NOT NULL,"
        "sender TEXT NOT NULL,"
        "text TEXT NOT NULL,"
        "timestamp TEXT NOT NULL,"
        "msgId TEXT,"
        "FOREIGN KEY(chat_id) REFERENCES chats(id))"
        );

    // Таблица профилей друзей
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS friend_profiles ("
        "uid TEXT PRIMARY KEY,"
        "name TEXT NOT NULL,"
        "about_me TEXT)"
        );

    //локальный профиль
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS local_profile ("
        "uid TEXT PRIMARY KEY,"
        "nickname TEXT,"
        "avatar_path TEXT,"
        "about_me TEXT)"
        );

    //таблица для ключей
    query.exec("CREATE TABLE IF NOT EXISTS session_keys ("
               "chat_id TEXT PRIMARY KEY,"
               "key_data BLOB NOT NULL)");

    //постоянная пара ключей
    query.exec("CREATE TABLE IF NOT EXISTS kx_identity ("
               "id INTEGER PRIMARY KEY CHECK (id=1),"
               "pub_key BLOB, priv_key BLOB)");

    // Таблица групповых ключей
    ok &= query.exec(
        "CREATE TABLE IF NOT EXISTS group_keys ("
        "chat_id TEXT PRIMARY KEY,"
        "key_data BLOB NOT NULL)"
        );

    // Индексы для ускорения
    ok &= query.exec("CREATE INDEX IF NOT EXISTS idx_messages_chat_id ON messages(chat_id)");
    ok &= query.exec("CREATE INDEX IF NOT EXISTS idx_messages_timestamp ON messages(timestamp)");

    return ok;
}

// Реализация методов
// Контакты
bool DatabaseManager::insertContact(const QString &uid, const QString &name, const QString &ip)
{
    QSqlQuery query;
    query.prepare("INSERT OR REPLACE INTO contacts (uid, name, ip) VALUES (:uid, :name, :ip)");
    query.bindValue(":uid", uid);
    query.bindValue(":name", name);
    query.bindValue(":ip", ip);
    return query.exec();
}

bool DatabaseManager::updateContactName(const QString &uid, const QString &newName)
{
    QSqlQuery query;
    query.prepare("UPDATE contacts SET name = :name WHERE uid = :uid");
    query.bindValue(":name", newName);
    query.bindValue(":uid", uid);
    return query.exec();
}

bool DatabaseManager::removeContact(const QString &uid)
{
    QSqlQuery query;
    query.prepare("DELETE FROM contacts WHERE uid = :uid");
    query.bindValue(":uid", uid);
    return query.exec();
}

QList<QStringList> DatabaseManager::loadAllContacts()
{
    QList<QStringList> result;
    QSqlQuery query("SELECT uid, name, ip FROM contacts");
    while (query.next()) {
        QStringList row;
        row << query.value(0).toString() << query.value(1).toString() << query.value(2).toString();
        result.append(row);
    }
    return result;
}

// Чаты
bool DatabaseManager::insertChat(const QString &chatId, int type, const QString &displayName)
{
    QSqlQuery query;
    query.prepare("INSERT OR REPLACE INTO chats (id, type, display_name) VALUES (:id, :type, :display_name)");
    query.bindValue(":id", chatId);
    query.bindValue(":type", type);
    query.bindValue(":display_name", displayName);
    return query.exec();
}

bool DatabaseManager::removeChat(const QString &chatId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM chats WHERE id = :id");
    query.bindValue(":id", chatId);
    bool ok = query.exec();
    // Удаляем также связанные сообщения и участников группы (ON DELETE CASCADE не работает без поддержки)
    if (ok) {
        QSqlQuery q2;
        q2.prepare("DELETE FROM messages WHERE chat_id = :id");
        q2.bindValue(":id", chatId);
        q2.exec();
        q2.prepare("DELETE FROM group_members WHERE chat_id = :id");
        q2.bindValue(":id", chatId);
        q2.exec();
        q2.prepare("DELETE FROM group_keys WHERE chat_id = :id");
        q2.bindValue(":id", chatId);
        q2.exec();
    }
    return ok;
}

QList<QPair<QString, int>> DatabaseManager::loadAllChats()
{
    QList<QPair<QString, int>> result;
    QSqlQuery query("SELECT id, type FROM chats ORDER BY pinned DESC");
    while (query.next()) {
        result.append(qMakePair(query.value(0).toString(), query.value(1).toInt()));
    }
    return result;
}

QString DatabaseManager::getChatDisplayName(const QString &chatId)
{
    QSqlQuery query;
    query.prepare("SELECT display_name FROM chats WHERE id = :id");
    query.bindValue(":id", chatId);
    if (query.exec() && query.next()) {
        return query.value(0).toString();
    }
    return QString();
}

// Групповые чаты
bool DatabaseManager::saveGroupChat(const QString &chatName, const QStringList &memberUids)
{
    // Сохраняем сам чат (тип = 1)
    if (!insertChat(chatName, 1, chatName))
        return false;

    // Удаляем старых участников
    QSqlQuery query;
    query.prepare("DELETE FROM group_members WHERE chat_id = :chat_id");
    query.bindValue(":chat_id", chatName);
    query.exec();

    // Вставляем новых
    for (const QString &uid : memberUids) {
        query.prepare("INSERT INTO group_members (chat_id, member_uid) VALUES (:chat_id, :uid)");
        query.bindValue(":chat_id", chatName);
        query.bindValue(":uid", uid);
        if (!query.exec()) {
            qDebug() << "Ошибка вставки участника группы:" << query.lastError().text();
        }
    }
    return true;
}

QStringList DatabaseManager::getGroupMembers(const QString &chatName)
{
    QStringList uids;
    QSqlQuery query;
    query.prepare("SELECT member_uid FROM group_members WHERE chat_id = :chat_id");
    query.bindValue(":chat_id", chatName);
    if (query.exec()) {
        while (query.next()) {
            uids.append(query.value(0).toString());
        }
    }
    return uids;
}

//удаление чатов
bool DatabaseManager::removeGroupChat(const QString &chatName)
{
    // Удаляем чат и всех его участников
    return removeChat(chatName);
}

// Сообщения
bool DatabaseManager::insertMessage(const QString &chatId, const QString &sender, const QString &text, const QString &timestamp, const QString &msgId)
{
    QSqlQuery query;
    query.prepare("INSERT INTO messages (chat_id, sender, text, timestamp, msgId) "
                  "VALUES (:chat_id, :sender, :text, :timestamp, :msgId)");
    query.bindValue(":chat_id", chatId);
    query.bindValue(":sender", sender);
    query.bindValue(":text", text);
    query.bindValue(":timestamp", timestamp);
    query.bindValue(":msgId", msgId.isEmpty() ? QString() : msgId);
    return query.exec();
}

QList<QPair<QString, QString>> DatabaseManager::loadMessages(const QString &chatId)
{
    QList<QPair<QString, QString>> messages;
    QSqlQuery query;
    query.prepare("SELECT timestamp, sender || ':' || text FROM messages WHERE chat_id = :chat_id ORDER BY timestamp ASC");
    query.bindValue(":chat_id", chatId);
    if (query.exec()) {
        while (query.next()) {
            messages.append(qMakePair(query.value(0).toString(), query.value(1).toString()));
        }
    }
    return messages;
}

// Профили друзей
bool DatabaseManager::saveFriendProfile(const QString &uid, const QString &name, const QString &aboutMe)
{
    QSqlQuery query;
    query.prepare("INSERT OR REPLACE INTO friend_profiles (uid, name, about_me) VALUES (:uid, :name, :about_me)");
    query.bindValue(":uid", uid);
    query.bindValue(":name", name);
    query.bindValue(":about_me", aboutMe);
    return query.exec();
}

QStringList DatabaseManager::getFriendDataByUid(const QString &uid, QString &outName)
{
    QSqlQuery query;
    query.prepare("SELECT uid, name, about_me FROM friend_profiles WHERE uid = :uid");
    query.bindValue(":uid", uid);
    if (query.exec() && query.next()) {
        outName = query.value(1).toString();
        return QStringList() << query.value(0).toString() << query.value(1).toString() << query.value(2).toString();
    }
    return QStringList();
}

QStringList DatabaseManager::getFriendDataByName(const QString &searchName, QString &outUid)
{
    QSqlQuery query;
    query.prepare("SELECT uid, name, about_me FROM friend_profiles WHERE name = :name");
    query.bindValue(":name", searchName);
    if (query.exec() && query.next()) {
        outUid = query.value(0).toString();
        return QStringList() << query.value(0).toString() << query.value(1).toString() << query.value(2).toString();
    }
    return QStringList();
}

//методы для локального профиля и юид
QByteArray DatabaseManager::getLocalUid()
{
    if (!db.isOpen()) {
        qWarning() << "getLocalUid: БД не открыта";
        return QByteArray();
    }

    QSqlQuery query;
    query.exec("SELECT uid FROM local_profile LIMIT 1");
    if (query.next()) {
        return query.value(0).toByteArray();
    }

    // Нет записи – генерируем новый UID
    QUuid newId = QUuid::createUuid();
    QByteArray uid = newId.toByteArray();
    QSqlQuery insert;
    insert.prepare("INSERT INTO local_profile (uid) VALUES (:uid)");
    insert.bindValue(":uid", QString::fromUtf8(uid));
    if (!insert.exec()) {
        qCritical() << "Ошибка вставки UID:" << insert.lastError().text();
        return QByteArray();
    }
    return uid;
}

bool DatabaseManager::saveLocalProfile(const QString &nickname, const QString &avatarPath, const QString &aboutMe)
{
    if (!db.isOpen()) {
        qWarning() << "saveLocalProfile: БД не открыта";
        return false;
    }

    QByteArray uid = getLocalUid();
    if (uid.isEmpty()) {
        qWarning() << "saveLocalProfile: не удалось получить uid";
        return false;
    }

    QSqlQuery query;
    query.prepare("UPDATE local_profile SET nickname = :nickname, avatar_path = :avatar, about_me = :about WHERE uid = :uid");
    query.bindValue(":nickname", nickname.trimmed());
    query.bindValue(":avatar", avatarPath.trimmed());
    query.bindValue(":about", aboutMe.trimmed());
    query.bindValue(":uid", QString::fromUtf8(uid));
    if (!query.exec()) {
        qCritical() << "saveLocalProfile ошибка:" << query.lastError().text();
        return false;
    }
    return true;
}

QStringList DatabaseManager::loadLocalProfile()
{
    QStringList result;
    if (!db.isOpen()) {
        qWarning() << "loadLocalProfile: БД не открыта";
        return result;
    }

    QSqlQuery query;
    query.exec("SELECT uid, nickname, avatar_path, about_me FROM local_profile LIMIT 1");
    if (query.next()) {
        result << query.value(0).toString()
        << query.value(1).toString()
        << query.value(2).toString()
        << query.value(3).toString();
    }
    return result;
}

//закрепление и открепление чата
bool DatabaseManager::setChatPinned(const QString &chatId, bool pinned)
{
    QSqlQuery query;
    query.prepare("UPDATE chats SET pinned = :pinned WHERE id = :id");
    query.bindValue(":pinned", pinned ? 1 : 0);
    query.bindValue(":id", chatId);
    return query.exec();
}

bool DatabaseManager::isChatPinned(const QString &chatId)
{
    QSqlQuery query;
    query.prepare("SELECT pinned FROM chats WHERE id = :id");
    query.bindValue(":id", chatId);
    if (query.exec() && query.next()) {
        return query.value(0).toInt() == 1;
    }
    return false;
}

//работа с ключами
bool DatabaseManager::saveSessionKey(const QString &chatId, const QByteArray &key)
{
    QSqlQuery query(db);
    query.prepare("INSERT OR REPLACE INTO session_keys (chat_id, key_data) VALUES (:id, :key)");
    query.bindValue(":id", chatId);
    query.bindValue(":key", key);
    return query.exec();
}

QByteArray DatabaseManager::getSessionKey(const QString &chatId)
{
    QSqlQuery query(db);
    query.prepare("SELECT key_data FROM session_keys WHERE chat_id = :id");
    query.bindValue(":id", chatId);
    if (query.exec() && query.next()) {
        return query.value(0).toByteArray();
    }
    return QByteArray();
}

//постоянные ключи
bool DatabaseManager::saveKxKeyPair(const QByteArray &pub, const QByteArray &priv)
{
    QSqlQuery query(db);
    query.prepare("INSERT OR REPLACE INTO kx_identity (id, pub_key, priv_key) VALUES (1, :pub, :priv)");
    query.bindValue(":pub", pub);
    query.bindValue(":priv", priv);
    return query.exec();
}

bool DatabaseManager::loadKxKeyPair(QByteArray &pub, QByteArray &priv)
{
    QSqlQuery query(db);
    query.exec("SELECT pub_key, priv_key FROM kx_identity WHERE id=1");
    if (query.next()) {
        pub = query.value(0).toByteArray();
        priv = query.value(1).toByteArray();
        return !pub.isEmpty() && !priv.isEmpty();
    }
    return false;
}

//групповые ключи
bool DatabaseManager::saveGroupKey(const QString &chatId, const QByteArray &key)
{
    QSqlQuery query(db);
    query.prepare("INSERT OR REPLACE INTO group_keys (chat_id, key_data) VALUES (:id, :key)");
    query.bindValue(":id", chatId);
    query.bindValue(":key", key);
    return query.exec();
}

QByteArray DatabaseManager::loadGroupKey(const QString &chatId)
{
    QSqlQuery query(db);
    query.prepare("SELECT key_data FROM group_keys WHERE chat_id = :id");
    query.bindValue(":id", chatId);
    if (query.exec() && query.next()) {
        return query.value(0).toByteArray();
    }
    return QByteArray();
}