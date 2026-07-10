#include "chatstoragemanager.h"

ChatStorageManager::ChatStorageManager(QObject *parent)
    : QObject{parent}
{}

//генерация и запись уникального идентификатора пользователям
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
void ChatStorageManager::writeMessageToFile(const QString &chatKey, const QString &sender, const QString &message, const QString &msgId)
{
    QString cleanKey = chatKey.trimmed();
    QFile historyFile("history_" + cleanKey + ".txt");
    if (historyFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&historyFile);
        if (!msgId.isEmpty()) {
            // msgId имеет формат UID_timestamp, извлекаем timestamp
            int underscore = msgId.indexOf('_');
            QString timestamp = (underscore != -1) ? msgId.mid(underscore + 1) : msgId;
            out << timestamp << ";" << sender.trimmed() << ":" << message << "\n";
        } else {
            out << sender.trimmed() << ":" << message << "\n"; // старый формат
        }
        historyFile.close();
    }
}

// Метод для записи списка чатов
void ChatStorageManager::saveChatToFile(const QString &uid)
{
    if (uid.isEmpty() || uid == "Grup" || uid == "Группа") return;

    // Проверяем, нет ли уже такого чата
    QFile checkFile("chats.txt");
    if (checkFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&checkFile);
        in.setCodec("UTF-8");
        while (!in.atEnd()) {
            QString line = in.readLine().trimmed();
            if (line == (QStringLiteral("Лично;") + uid)) {
                checkFile.close();
                return;
            }
        }
        checkFile.close();
    }

    QFile chatsFile("chats.txt");
    if (chatsFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&chatsFile);
        out.setCodec("UTF-8");
        out << QStringLiteral("Лично;") << uid.trimmed() << "\n";
        chatsFile.close();
    }
}

// специальный метод для создания беседы
void ChatStorageManager::saveGroupChatToFile(const QString &chatName, const QStringList &memberUids)
{
    if (chatName.isEmpty()) return;

    QString membersStr = memberUids.join(",");
    QString record = QStringLiteral("Беседа;") + chatName.trimmed() + ";" + membersStr;
    // Проверяем, нет ли уже такой беседы
    QFile checkFile("chats.txt");
    if (checkFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&checkFile);

        in.setCodec("UTF-8");

        while (!in.atEnd()) {
            if (in.readLine().trimmed() == record) {
                checkFile.close();
                return;
            }
        }
        checkFile.close();
    }

    QFile chatsFile("chats.txt");
    if (chatsFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&chatsFile);

        out.setCodec("UTF-8");

        out << record << "\n";
        chatsFile.close();
    }
}

//метод поиска участников по uid
QStringList ChatStorageManager::getGroupMembers(const QString &chatName)
{
    QStringList uids;
    QFile chatsFile("chats.txt");
    if (!chatsFile.open(QIODevice::ReadOnly | QIODevice::Text)) return uids;

    QTextStream in(&chatsFile);

    in.setCodec("UTF-8");

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.startsWith("Беседа;")) {
            QStringList parts = line.split(";");
            if (parts.size() >= 3 && parts[1] == chatName) {
                uids = parts[2].split(","); // Разбиваем обратно по запятой
                break;
            }
        }
    }
    chatsFile.close();
    return uids;
}


// Метод для сохранения контакта в файл
void ChatStorageManager::saveContactToFile(const QString &uid, const QString &name, const QString &ip)
{
    QFile checkFile("contacts.txt");
    if (checkFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&checkFile);
        in.setCodec("UTF-8");
        while (!in.atEnd()) {
            QStringList parts = in.readLine().trimmed().split(";");
            if (!parts.isEmpty() && parts[0] == uid.trimmed()) {
                checkFile.close();
                return; // уже есть такой контакт
            }
        }
        checkFile.close();
    }

    QFile contactsFile("contacts.txt");
    if (contactsFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&contactsFile);
        out.setCodec("UTF-8");
        out << uid.trimmed() << ";" << name.trimmed() << ";" << ip.trimmed() << "\n";
        contactsFile.close();
    }
}

//метод для обновления контактов в списке друзей
bool ChatStorageManager::updateContactName(const QString &uid, const QString &newName)
{
    QFile file("contacts.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QStringList lines;
    QTextStream in(&file);
    bool found = false;
    while (!in.atEnd()) {
        QString line = in.readLine();
        QStringList parts = line.trimmed().split(";");
        if (parts.size() >= 3 && parts[0] == uid) {
            lines.append(uid + ";" + newName + ";" + parts[2]);
            found = true;
        } else {
            lines.append(line);
        }
    }
    file.close();

    if (!found) return false;

    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;

    QTextStream out(&file);
    for (const QString &line : lines) {
        out << line << "\n";
    }
    file.close();
    return true;
}

QStringList ChatStorageManager::getFriendDataByUid(const QString &uid, QString &outName)
{
    QStringList result;
    QFile file("friends_profiles.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return result;

    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        QStringList parts = line.split(";");
        if (parts.size() >= 3 && parts[0] == uid) {
            result = parts; // [uid, name, aboutMe]
            outName = parts[1];
            break;
        }
    }
    file.close();
    return result;
}

// Метод для выгрузки из контактов
void ChatStorageManager::loadContacts()
{
    QFile contactsFile("contacts.txt");
    if (!contactsFile.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QTextStream in(&contactsFile);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        QStringList parts = line.split(";");
        if (parts.size() < 3) continue; // uid;name;ip

        emit contactLoaded(parts[0], parts[1], parts[2]); // uid, name, ip
    }
    contactsFile.close();
}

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
        qDebug() << "💾 ФАЙЛ: Профиль успешно прочитан менеджером хранилища.";
    } else {
        qDebug() << "⚠️ ФАЙЛ: Файл профиля profile.txt не найден. Используются пустые значения.";
    }
}

void ChatStorageManager::loadChats()
{
    QFile chatsFile("chats.txt");
    if (!chatsFile.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QTextStream in(&chatsFile);
    in.setCodec("UTF-8"); // Фиксируем UTF-8 для чтения

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line == "Grup" || line == "Группа") continue;

        // Если строка содержит мусор вида ГђВ›ГђВё, переводим её обратно в нормальный текст
        if (line.contains("Гђ") || line.contains("Рђ") || line.contains("СЃ")) {
            QByteArray rawBytes = line.toLatin1(); // Откатываем двойную кодировку
            line = QString::fromUtf8(rawBytes);    // Превращаем в чистый русский UTF-8
        }
        // --------------------------------------------

        if (line.startsWith("Лично;")) {
            QStringList parts = line.split(";");
            if (parts.size() >= 2) {
                emit chatLoaded(parts[1], 0); // 0 - личный (UID)
            }
        } else if (line.startsWith("Беседа;")) {
            QStringList parts = line.split(";");
            if (parts.size() >= 2) {
                emit chatLoaded(parts[1], 1); // 1 - группа (название)
            }
        } else {
            // старый формат (просто имя) — считаем личным по имени, но лучше мигрировать
            emit chatLoaded(line, 0);
        }
    }
    chatsFile.close();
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
        qDebug() << "💾 ФАЙЛ: Обновленные данные профиля успешно сохранены в profile.txt";
    } else {
        qDebug() << "❌ ОШИБКА ФАЙЛА: Не удалось сохранить профиль:" << file.errorString();
    }
}

// 1. Новый метод: Сохраняет или перезаписывает профиль друга по его уникальному UID
void ChatStorageManager::saveFriendProfileData(const QString &uid, const QString &nickname, const QString &aboutMe)
{
    // Гарантируем создание папки для кэша картинок
    QDir dir;
    if (!dir.exists("cache_profiles")) {
        dir.mkdir("cache_profiles");
    }

    QMap<QString, QStringList> directory;

    // Читаем старую общую базу профилей друзей, если она существует
    QFile fileRead("friends_profiles.txt");
    if (fileRead.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&fileRead);

        in.setCodec("UTF-8");

        while (!in.atEnd()) {
            QString line = in.readLine().trimmed();
            QStringList parts = line.split(";");
            if (parts.size() >= 3) {
                directory[parts[0]] = parts; // Ключ для поиска — UID
            }
        }
        fileRead.close();
    }

    // Добавляем новую запись или перезаписываем старую (если друг сменил ник или статус)
    directory[uid.trimmed()] = QStringList() << uid.trimmed() << nickname.trimmed() << aboutMe.trimmed();

    // Записываем всю обновленную базу обратно в файл friends_profiles.txt
    QFile fileWrite("friends_profiles.txt");
    if (fileWrite.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&fileWrite);

        out.setCodec("UTF-8");

        for (auto it = directory.begin(); it != directory.end(); ++it) {
            out << it.value().join(";") << "\n";
        }
        fileWrite.close();
        qDebug() << "💾 ФАЙЛ: База профилей друзей обновлена на диске для:" << nickname;
    }
}

// 2. Новый метод: Ищет данные друга по его отображаемому имени (нужно для вызова формы из UI)
QStringList ChatStorageManager::getFriendDataByName(const QString &searchName, QString &outUid)
{
    QStringList result; // Вернет список: [0] - UID, [1] - Ник, [2] - О себе
    QFile file("friends_profiles.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return result;

    QTextStream in(&file);

    in.setCodec("UTF-8");

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        QStringList parts = line.split(";");
        if (parts.size() >= 3 && parts[1] == searchName.trimmed()) {
            result = parts;
            outUid = parts[0]; // Передаем UID обратно в MainWindow по ссылке
            break;
        }
    }
    file.close();
    return result;
}

//удаление контактов
bool ChatStorageManager::removeContactFromFile(const QString &uid)
{
    QFile file("contacts.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QStringList lines;
    QTextStream in(&file);
    bool found = false;
    while (!in.atEnd()) {
        QString line = in.readLine();
        QStringList parts = line.trimmed().split(";");
        if (parts.size() >= 3 && parts[0] == uid) {
            found = true;
            continue;
        }
        lines.append(line);
    }
    file.close();

    if (!found) return false;

    if (lines.isEmpty()) {
        return file.remove();
    }

    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;

    QTextStream out(&file);
    for (const QString &line : lines) {
        out << line << "\n";
    }
    file.close();
    return true;
}


