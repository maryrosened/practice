#include "mainwindow.h"
#include "ui_mainwindow.h"

//конструктор
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , currentChatPeerName("") // Изначально мы ни на кого не кликнули
    , myAvatarFileName("")
    , currentActiveChat("Группа")

{
    ui->setupUi(this);
    //отключение ввода в окно с историей чата
    ui->messageList->setReadOnly(true);
    ui->messageList->setFocusPolicy(Qt::NoFocus); // полностью убираем фокус клавиатуры
    indicatorManager = new IndicatorManager(ui->contactsList, ui->chatsList, this);

    setWindowTitle("Мой еле говорящий чадик");

    storageManager = new ChatStorageManager(this);

    localUniqueId = storageManager->getPersistentClientId(); // вместо QUuid::createUuid()


    // Подключаем сигнал: когда менеджер прочитает контакт с диска — UI добавит его на форму
    connect(storageManager, &ChatStorageManager::contactLoaded, this, [this](const QString &uid, const QString &name, const QString &ip) {
        Q_UNUSED(ip); // IP не используем, но он может пригодиться позже
        QListWidgetItem *item = new QListWidgetItem(name);
        item->setData(Qt::UserRole, uid); // сохраняем UID
        item->setData(Qt::UserRole + 1, name);
        ui->contactsList->addItem(item);
    });

    // загрузка сохраненных контактов из файла через менеджер
    storageManager->loadContacts();

    // загрузка данных профиля из файла через менеджер
    // Передаем переменные по ссылке, менеджер сам заполнит их данными из файла profile.txt
    storageManager->loadProfile(myNickname, myAvatarFullPath, myAvatarFileName, myAboutMe);

    // Если профиль успешно прочитан, приветствуем пользователя в логе
    if (!myNickname.isEmpty()) {
        appendToLog(QString::fromUtf8("Система"),
                    QString::fromUtf8("Профиль автоматически загружен! Ваш ник: ") + myNickname, "");
    }

    // инициализация сетевого менеджера
    networkManager = new ChatNetworkManager(this);

    // получаем системные логи и пишем их на экран (в чат)
    connect(networkManager, &ChatNetworkManager::systemLogMessage, this, [this](const QString &sender, const QString &message) {
        appendToLog(sender, message, "");
    });


    // получаем входящие сообщения из сети
    connect(networkManager, &ChatNetworkManager::messageReceived, this, [this](const QString &finalChatKey, const QString &logSender, const QString &messageText, const QString &msgId) {
    bool chatExists = false;
    for (int i = 0; i < ui->chatsList->count(); ++i) {
        if (ui->chatsList->item(i)->data(Qt::UserRole).toString() == finalChatKey) {
            chatExists = true;
            break;
        }
    }
    if (!chatExists) {
        QString displayName = finalChatKey;
        int type = 1; // по умолчанию считаем группой/беседой (finalChatKey — читаемое имя)
        if (finalChatKey != "Группа") {
            // finalChatKey похож на UID (личка) только если это не "Группа" и не найден как название беседы
            QStringList members = storageManager->getGroupMembers(finalChatKey);
            if (members.isEmpty()) {
                type = 0; // личный чат — finalChatKey это UID
                QString name;
                QStringList data = storageManager->getFriendDataByUid(finalChatKey, name);
                displayName = name.isEmpty() ? finalChatKey : name;
            }
        }
        QListWidgetItem *item = new QListWidgetItem(displayName);
        item->setData(Qt::UserRole, finalChatKey);
        item->setData(Qt::UserRole + 1, displayName); // чистое имя
        item->setData(Qt::UserRole + 2, type);
        ui->chatsList->addItem(item);
        storageManager->saveChatToFile(finalChatKey);
        }

        storageManager->writeMessageToFile(finalChatKey, logSender, messageText, msgId);

        if (currentActiveChat.trimmed() == finalChatKey.trimmed()) {
            appendToLog(logSender, messageText, "");
        } else {
            indicatorManager->setChatUnread(finalChatKey, true);
            qDebug() << "UI: Чат свернут. Сообщение ушло в файл истории:" << finalChatKey;
        }

    });

    // аолучаем изменения в Онлайне
    connect(networkManager, &ChatNetworkManager::peerOnlineChanged, this, [this](const QByteArray &id, const QString &name, const QHostAddress &ip, bool isOnline) {
        Q_UNUSED(ip);
        if (isOnline) {
            bool exists = false;
            for (int i = 0; i < ui->onlineList->count(); ++i) {
                if (ui->onlineList->item(i)->data(Qt::UserRole).toByteArray() == id) {
                    ui->onlineList->item(i)->setText(name);
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                QListWidgetItem *item = new QListWidgetItem(name);
                item->setData(Qt::UserRole, id);
                ui->onlineList->addItem(item);
            }
        }
        else {
            for (int i = 0; i < ui->onlineList->count(); ++i) {
                if (ui->onlineList->item(i)->data(Qt::UserRole).toByteArray() == id) {
                    QListWidgetItem *item = ui->onlineList->takeItem(i);
                    delete item;
                    break;
                }
            }
        }
        indicatorManager->setContactOnline(QString::fromUtf8(id), isOnline);
    });

    // подключаем для профиля
    connect(networkManager, &ChatNetworkManager::profileReceived,
            this, &MainWindow::onProfileReceived);

    // запускаем сеть
    networkManager->startNetwork(myNickname, localUniqueId);


    // автоматическая загрузка истории чата при запуске
    // 1. Общая группа должна быть на экране всегда по умолчанию
    if (ui->chatsList->findItems(QString::fromUtf8("Группа"), Qt::MatchExactly).isEmpty()) {
        QListWidgetItem *groupItem = new QListWidgetItem(QString::fromUtf8("Группа"));
        groupItem->setData(Qt::UserRole, "Группа");
        groupItem->setData(Qt::UserRole + 1, "Группа");
        groupItem->setData(Qt::UserRole + 2, -1); // -1 для общего чата
        ui->chatsList->addItem(groupItem);
    }

    // 2. Настраиваем связь: когда менеджер прочитает чат с диска — UI добавит его в список
    connect(storageManager, &ChatStorageManager::chatLoaded, this, [this](const QString &chatId, int type) {
        // Проверяем, нет ли уже такого чата в списке
        for (int i = 0; i < ui->chatsList->count(); ++i) {
            if (ui->chatsList->item(i)->data(Qt::UserRole).toString() == chatId)
                return; // уже есть
        }

        QString displayName;
        if (type == 0) { // Личный чат — идентификатор это UID собеседника
            QString name;
            QStringList data = storageManager->getFriendDataByUid(chatId, name);
            displayName = name.isEmpty() ? chatId : name;
        } else { // Групповой чат — идентификатор это название группы
            displayName = chatId;
        }

        QListWidgetItem *item = new QListWidgetItem(displayName);
        item->setData(Qt::UserRole, chatId);
        item->setData(Qt::UserRole + 1, displayName); // <-- ДОБАВИТЬ (чистое имя)
        item->setData(Qt::UserRole + 2, type);
        ui->chatsList->addItem(item);
    });

    // 3. Даём команду менеджеру выгрузить чаты
    storageManager->loadChats();

    // Устанавливаем фокус по умолчанию на Группу
    currentChatPeerName = "";
    currentActiveChat = "Группа";
}

//деструктор
MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::on_sendMessage_clicked()
{
    QString message = ui->inputMessage->text().trimmed();
    if (message.isEmpty()) return;
    if (ProtocolUtils::containsForbiddenChars(message)) {
        QMessageBox::warning(this, QString::fromUtf8("Внимание"), ProtocolUtils::forbiddenCharsWarning());
        return;
    }

    // Проверяем, группа ли это
    QStringList membersUids = storageManager->getGroupMembers(currentActiveChat);
    bool isGroup = !membersUids.isEmpty();

    if (currentActiveChat == "Группа" || currentActiveChat == "Grup") {
        isGroup = false;
        membersUids.clear();
    }

    // Отправляем в сеть (membersUids — список UID)
    networkManager->sendMessage(currentActiveChat, message, isGroup, membersUids);

    // Сохраняем чат
    if (isGroup) {
        storageManager->saveGroupChatToFile(currentActiveChat, membersUids);
    } else {
        storageManager->saveChatToFile(currentActiveChat);
    }

    storageManager->writeMessageToFile(currentActiveChat, "Вы", message);
    appendToLog("Вы", message, "");
    ui->inputMessage->clear();
}

void MainWindow::on_inputMessage_returnPressed()
{
    on_sendMessage_clicked();
}

void MainWindow::appendToLog(const QString &sender, const QString &message, const QString &avatarPathOrName)
{
    QString avatarHtml = "";

    // МЫ ДОБАВЛЯЕМ ПРОВЕРКУ: Файл должен физически существовать на диске и путь должен быть полным
    if (!avatarPathOrName.isEmpty() && QFile::exists(avatarPathOrName) && QFileInfo(avatarPathOrName).isAbsolute()) {
        QString fileUrl = QUrl::fromLocalFile(avatarPathOrName).toString();
        avatarHtml = QString("<img src='%1' width='35' height='35' style='vertical-align: middle; border-radius: 50%; margin-right: 8px;'> ")
                         .arg(fileUrl);
    }

    // Собираем и выводим HTML
    QString htmlResult = QString("%1<b>%2:</b> %3").arg(avatarHtml, sender, message);
    ui->messageList->append(htmlResult);
}


void MainWindow::on_profile_clicked()
{
    // 1. Создаем окно
    ProfileDialog dialog(this);

    // 2. Передаем в него текущие данные, которые ХРАНЯТСЯ в MainWindow
    // (они у вас загружаются при старте программы в переменные класса)
    dialog.setInitialNickname(this->myNickname);
    dialog.setInitialAboutMe(this->myAboutMe);

    // 3. Открываем окно
    if (dialog.exec() == QDialog::Accepted) {
        // 4. Если пользователь нажал "Сохранить", забираем новые данные
        this->myNickname = dialog.getNickname();
        this->myAboutMe = dialog.getAboutMe();

        storageManager->saveProfileToFile(this->myNickname, "my_avatar.png", this->myAboutMe);
        networkManager->updateNickname(this->myNickname);

        // НОВОЕ: рассылаем обновлённый профиль всем подключённым друзьям
        networkManager->broadcastMyProfile();

        qDebug() << "✅ Профиль успешно изменен локально и разослан друзьям!";
    }
}



void MainWindow::on_onlineList_itemClicked(QListWidgetItem *item)
{
    if (!item) return;
    QByteArray uid = item->data(Qt::UserRole).toByteArray();
    QString uidStr = QString::fromUtf8(uid);
    QString name = item->text();

    // Проверяем, есть ли уже чат с этим UID
    for (int i = 0; i < ui->chatsList->count(); ++i) {
        if (ui->chatsList->item(i)->data(Qt::UserRole).toString() == uidStr)
            return;
    }
    QListWidgetItem *chatItem = new QListWidgetItem(name);
    chatItem->setData(Qt::UserRole, uidStr);
    chatItem->setData(Qt::UserRole + 1, name);
    chatItem->setData(Qt::UserRole + 2, 0);
    ui->chatsList->addItem(chatItem);
    storageManager->saveChatToFile(uidStr);
}


void MainWindow::on_contactsList_itemClicked(QListWidgetItem *item)
{
    if (!item) return;

    QString uid = item->data(Qt::UserRole).toString();
    if (uid.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Нет UID для этого контакта.");
        return;
    }

    // Получаем данные из кэша по UID
    QString name;
    QStringList friendData = storageManager->getFriendDataByUid(uid, name); // если такого метода нет, нужно добавить
    if (friendData.isEmpty()) {
        QMessageBox::information(this, "Профиль", "Профиль ещё не получен.");
        return;
    }

    QString aboutMe = friendData[2];
    QString avatarPath = "cache_profiles/" + uid + ".png";

    // Создаём диалог с новым конструктором
    FriendProfile *dialog = new FriendProfile(uid, name, aboutMe, avatarPath, this, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();

    // Запрос свежих данных в фоне
    networkManager->requestProfileFromPeer(uid);
}


void MainWindow::on_addContacts_clicked()
{
    QListWidgetItem* currentOnlineItem = ui->onlineList->currentItem();
    if (!currentOnlineItem) return;

    QString name = currentOnlineItem->text();
    QByteArray uid = currentOnlineItem->data(Qt::UserRole).toByteArray();

    // Проверяем по UID, а не по имени
    for (int i = 0; i < ui->contactsList->count(); ++i) {
        if (ui->contactsList->item(i)->data(Qt::UserRole).toByteArray() == uid)
            return;
    }

    QListWidgetItem *newContactItem = new QListWidgetItem(name);
    newContactItem->setData(Qt::UserRole, uid);
    ui->contactsList->addItem(newContactItem);

    storageManager->saveContactToFile(QString::fromUtf8(uid), name, "");
    //запрашиваем профиль у добавленного друга
    networkManager->requestProfileFromPeer(name);
}


void MainWindow::on_chatsList_itemClicked(QListWidgetItem *item)
{
    if (!item) return;
    QString chatId = item->data(Qt::UserRole).toString();
    int type = item->data(Qt::UserRole + 2).toInt();
    indicatorManager->resetChatUnread(chatId); // сброс индикатора

    if (currentActiveChat == chatId) return;

    currentActiveChat = chatId;
    currentChatPeerName = (type == 1) ? "" : chatId;

    ui->messageList->clear();

    QFile historyFile("history_" + chatId + ".txt");
    if (!historyFile.exists()) return;
    if (!historyFile.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QTextStream in(&historyFile);
    QList<QPair<QString, QString>> messages; // (timestamp, строка "Отправитель:Текст")

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        // Ищем разделитель ";" между timestamp и остальной частью
        int semicolon = line.indexOf(';');
        QString timestamp;
        QString content;
        if (semicolon != -1) {
            timestamp = line.left(semicolon);
            content = line.mid(semicolon + 1);
        } else {
            // Старый формат: нет timestamp — присваиваем "0"
            timestamp = "0";
            content = line;
        }
        messages.append(qMakePair(timestamp, content));
    }
    historyFile.close();

    // Сортировка по timestamp (лексикографически)
    std::sort(messages.begin(), messages.end(),
              [](const QPair<QString, QString> &a, const QPair<QString, QString> &b) {
                  return a.first < b.first;
              });

    // Вывод в лог
    for (const auto &pair : messages) {
        QString line = pair.second;
        int colonIndex = line.indexOf(":");
        if (colonIndex != -1) {
            QString sender = line.left(colonIndex);
            QString text = line.mid(colonIndex + 1);
            appendToLog(sender, text, "");
        }
    }
}


void MainWindow::on_chat_pushButton_clicked()
{
    // 1. Собираем контакты с UID
    QList<SelectedUser> contacts;
    for (int i = 0; i < ui->contactsList->count(); ++i) {
        QListWidgetItem *item = ui->contactsList->item(i);
        SelectedUser user;
        user.name = item->text();
        user.uid = item->data(Qt::UserRole).toString();
        if (!user.uid.isEmpty()) {
            contacts.append(user);
        }
    }

    CreateChat dialog(this);
    // (опционально) можно передать контакты через setContacts, но пока не обязательно

    if (dialog.exec() == QDialog::Accepted) {
        QString newChatName = dialog.getChatName();
        QList<SelectedUser> participants = dialog.getSelectedContacts();

        QStringList memberUids;
        for (const SelectedUser &user : participants) {
            memberUids.append(user.uid);
        }

        QString myUid = QString::fromUtf8(localUniqueId);
        if (!memberUids.contains(myUid)) {
            memberUids.append(myUid);
        }

        storageManager->saveGroupChatToFile(newChatName, memberUids);
        // Добавляем в UI
        QListWidgetItem *item = new QListWidgetItem(newChatName);
        item->setData(Qt::UserRole, newChatName);
        item->setData(Qt::UserRole + 1, newChatName);
        item->setData(Qt::UserRole + 2, 1);
        ui->chatsList->addItem(item);
        storageManager->writeMessageToFile(newChatName, "Система", "Вы создали беседу '" + newChatName + "'");
    }
}

//удаление контакта друга
void MainWindow::deleteFriend(const QString &uid)
{
    if (storageManager->removeContactFromFile(uid)) {
        // Находим и удаляем элемент по UID
        for (int i = 0; i < ui->contactsList->count(); ++i) {
            QListWidgetItem *item = ui->contactsList->item(i);
            if (item->data(Qt::UserRole).toString() == uid) {
                delete item;
                break;
            }
        }
    } else {
        QMessageBox::warning(this, "Ошибка", "Не удалось удалить контакт.");
    }
}

//автоматическое обновление имени контакта
void MainWindow::onProfileReceived(const QString &uid, const QString &name, const QString &aboutMe)
{
    if (storageManager->updateContactName(uid, name)) {
        // Обновляем элемент в списке контактов
        for (int i = 0; i < ui->contactsList->count(); ++i) {
            QListWidgetItem *item = ui->contactsList->item(i);
            if (item->data(Qt::UserRole).toString() == uid) {
                // Сохраняем чистое имя в UserRole+1
                item->setData(Qt::UserRole + 1, name);

                // Проверяем, онлайн ли этот контакт
                bool isOnline = false;
                for (int j = 0; j < ui->onlineList->count(); ++j) {
                    if (ui->onlineList->item(j)->data(Qt::UserRole).toByteArray() == uid.toUtf8()) {
                        isOnline = true;
                        break;
                    }
                }

                // Обновляем отображение через IndicatorManager (он поставит нужный эмодзи)
                indicatorManager->setContactOnline(uid, isOnline);
                break;
            }
        }

        // Аналогично для личных чатов, если хотите сохранить индикатор непрочитанных
        for (int i = 0; i < ui->chatsList->count(); ++i) {
            QListWidgetItem *item = ui->chatsList->item(i);
            int type = item->data(Qt::UserRole + 2).toInt();
            if (type == 0 && item->data(Qt::UserRole).toString() == uid) {
                item->setData(Qt::UserRole + 1, name);
                // Сохраняем имя, но не трогаем текст, так как он может содержать эмодзи непрочитанного
                // Для чатов лучше использовать отдельный метод обновления имени, но для простоты пока оставляем
                break;
            }
        }
    }
}