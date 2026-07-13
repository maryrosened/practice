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


//генерация и запись уникального идентификатора пользователям (остается пока в файле)
QByteArray ChatStorageManager::getPersistentClientId()
{
    QFile file("client_id.txt");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QByteArray id = file.readAll().trimmed();
        if (!id.isEmpty()) {
            return id;
        }
        file.close();
    }

    // Если файла нет или он пуст — генерируем новый
    QUuid newId = QUuid::createUuid();
    QByteArray id = newId.toByteArray();

    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(id);
        file.close();
    }

    return id;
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

// профиль текущего пользователя (в файле)
void ChatStorageManager::loadProfile(QString &nickname, QString &avatarFullPath, QString &avatarFileName, QString &aboutMe)
{
    QFile profileFile("profile.txt");
    if (profileFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&profileFile);

        in.setCodec("UTF-8");

        if (!in.atEnd()) {
            nickname = in.readLine().trimmed(); // Читаем 1-ю строку (Ник)
        }
        if (!in.atEnd()) {
            avatarFullPath = in.readLine().trimmed(); // Читаем 2-ю строку (Полный путь к фото)
            QFileInfo fileInfo(avatarFullPath);
            avatarFileName = fileInfo.fileName(); // Извлекаем короткое имя файла для сети
        }
        if (!in.atEnd()) {
            aboutMe = in.readLine().trimmed(); // Читаем 3-ю строку (О себе)
        }

        profileFile.close();
        qDebug() << "ФАЙЛ: Профиль успешно прочитан менеджером хранилища.";
    } else {
        qDebug() << "ФАЙЛ: Файл профиля profile.txt не найден. Используются пустые значения.";
    }
}

void ChatStorageManager::saveProfileToFile(const QString &nickname, const QString &avatarPath, const QString &aboutMe)
{
    QFile file("profile.txt");
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);

        out.setCodec("UTF-8");

        out << nickname.trimmed() << "\n";       // 1-я строка: Никнейм
        out << avatarPath.trimmed() << "\n";     // 2-я строка: Путь к картинке
        out << aboutMe.trimmed() << "\n";        // 3-я строка: Информация "О себе"
        file.close();
        qDebug() << "ФАЙЛ: Обновленные данные профиля успешно сохранены в profile.txt";
    } else {
        qDebug() << "ОШИБКА ФАЙЛА: Не удалось сохранить профиль:" << file.errorString();
    }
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


