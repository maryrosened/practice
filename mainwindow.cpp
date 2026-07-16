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
    ui->chatsList->setIconSize(QSize(32, 32)); // иначе аватарки обрежутся до дефолтных 16x16
    ui->contactsList->setIconSize(QSize(32, 32));
    ui->splitter->setSizes({750, 250});

    //пкм по чатам
    ui->chatsList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->chatsList, &QListWidget::customContextMenuRequested, this, &MainWindow::showChatContextMenu);

    //пкм по списку онлайна
    ui->onlineList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->onlineList, &QListWidget::customContextMenuRequested, this, &MainWindow::showPeerContextMenu);

    //пкм по контактам
    ui->contactsList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->contactsList, &QListWidget::customContextMenuRequested, this, &MainWindow::showPeerContextMenu);

    setWindowTitle("Мой еле говорящий чадик");

    storageManager = new ChatStorageManager(this);

    localUniqueId = storageManager->getPersistentClientId(); // вместо QUuid::createUuid()


    // Подключаем сигнал: когда менеджер прочитает контакт с диска — UI добавит его на форму
    connect(storageManager, &ChatStorageManager::contactLoaded, this, [this](const QString &uid, const QString &name, const QString &ip) {
        Q_UNUSED(ip); // IP не используем, но он может пригодиться позже
        QListWidgetItem *item = new QListWidgetItem(name);
        item->setData(Qt::UserRole, uid); // сохраняем UID
        item->setData(Qt::UserRole + 1, name);
        item->setIcon(circularAvatarIcon(uid, name));
        ui->contactsList->addItem(item);
        // По умолчанию считаем оффлайн, пока не придёт радар-пинг от этого
        // UID — иначе после запуска у контактов нет вообще никакого кружка,
        // пока кто-то первым не появится/не пропадёт из сети.
        indicatorManager->setContactOnline(uid, false);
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
    networkManager->setStorageManager(storageManager);

    //для отправления участников чата
    connect(networkManager, &ChatNetworkManager::groupInviteReceived,
            this, [this](const QString &chatId, const QStringList &members) {
                // Проверяем, нет ли уже такого чата в списке
                for (int i = 0; i < ui->chatsList->count(); ++i) {
                    if (ui->chatsList->item(i)->data(Qt::UserRole).toString() == chatId)
                        return;
                }
                // Создаём элемент списка
                QListWidgetItem *item = new QListWidgetItem(chatId);
                item->setData(Qt::UserRole, chatId);
                item->setData(Qt::UserRole + 1, chatId);
                item->setData(Qt::UserRole + 2, 1); // тип 1 – группа
                item->setIcon(circularAvatarIcon(chatId, chatId));
                applyChatStyle(item, chatId);
                ui->chatsList->addItem(item);
            });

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
        item->setIcon(circularAvatarIcon(finalChatKey, displayName)); // фото или буква — для любого типа
        ui->chatsList->addItem(item);
        storageManager->saveChatToFile(finalChatKey);
        }

        storageManager->writeMessageToFile(finalChatKey, logSender, messageText, msgId);

        if (currentActiveChat.trimmed() == finalChatKey.trimmed()) {
            appendToLog(logSender, messageText, "");
        } else {
            indicatorManager->incrementChatUnread(finalChatKey);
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
        groupItem->setIcon(circularAvatarIcon("Группа", "Группа"));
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
        item->setIcon(circularAvatarIcon(chatId, displayName)); // фото или цветной кружок с буквой
        applyChatStyle(item, chatId);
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

        qDebug() << " Профиль успешно изменен локально и разослан друзьям!";
    }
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
    newContactItem->setIcon(circularAvatarIcon(QString::fromUtf8(uid), name));
    ui->contactsList->addItem(newContactItem);

    // Добавить в контакты можно только того, кто прямо сейчас в списке "Онлайн" —
    // значит, в момент добавления он точно на связи. Раньше это нигде явно не
    // проставлялось, и первая же перерисовка (например, когда придёт профиль)
    // считала его оффлайн по умолчанию — отсюда красный кружок сразу после добавления.
    indicatorManager->setContactOnline(QString::fromUtf8(uid), true);

    storageManager->saveContactToFile(QString::fromUtf8(uid), name, "");
    //запрашиваем профиль у добавленного друга
    networkManager->requestProfileFromPeer(name);
}


void MainWindow::on_chatsList_itemClicked(QListWidgetItem *item)
{
    if (!item) return;
    QString chatId = item->data(Qt::UserRole).toString();
    int type = item->data(Qt::UserRole + 2).toInt();

    // Сброс индикатора непрочитанных
    indicatorManager->resetChatUnread(chatId);

    if (currentActiveChat == chatId) return;

    currentActiveChat = chatId;
    currentChatPeerName = (type == 1) ? "" : chatId;

    ui->messageList->clear();

    // Загрузка истории из БД
    QList<QPair<QString, QString>> messages = storageManager->loadHistory(chatId);
    for (const auto &pair : messages) {
        QString line = pair.second; // строка "Отправитель:Текст"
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
    dialog.setContacts(contacts); // список уже собран выше, без обращения к БД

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
        // Отправляем приглашение всем участникам (кроме себя)
        QStringList allUids = memberUids;
        if (!allUids.contains(QString::fromUtf8(localUniqueId)))
            allUids.append(QString::fromUtf8(localUniqueId));
        QString invitePacket = QString("%1;GROUP_INVITE;%2;%3\n")
                                   .arg(myNickname)
                                   .arg(newChatName)
                                   .arg(allUids.join(','));
        for (const QString &uid : allUids) {
            if (uid != QString::fromUtf8(localUniqueId)) {
                networkManager->sendRawPacket(uid, invitePacket);
            }
        }

        // Добавляем в UI
        QListWidgetItem *item = new QListWidgetItem(newChatName);
        item->setData(Qt::UserRole, newChatName);
        item->setData(Qt::UserRole + 1, newChatName);
        item->setData(Qt::UserRole + 2, 1);
        item->setIcon(circularAvatarIcon(newChatName, newChatName));
        applyChatStyle(item, newChatName);
        ui->chatsList->addItem(item);
        storageManager->writeMessageToFile(newChatName, "Система", "Вы создали беседу '" + newChatName + "'");

        // Отправляем системное сообщение всем участникам, чтобы они создали чат
        QString systemMessage = QString("%1 добавил вас в группу '%2'").arg(myNickname, newChatName);
        networkManager->sendMessage(newChatName, systemMessage, true, memberUids);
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
        // Контакт: сразу перерисуется с новым именем (индикатор online/offline сохранится)
        indicatorManager->renameContact(uid, name);

        for (int i = 0; i < ui->contactsList->count(); ++i) {
            QListWidgetItem *contactItem = ui->contactsList->item(i);
            if (contactItem->data(Qt::UserRole).toString() == uid) {
                contactItem->setIcon(circularAvatarIcon(uid, name));
                break;
            }
        }

        // Личный чат с этим же UID (если он есть в списке чатов): тоже сразу
        // перерисуется с новым именем, счётчик непрочитанных при этом сохранится —
        // раньше здесь только обновлялись закэшированные данные, а видимый текст
        // не трогали "чтобы не затереть эмодзи", из-за чего имя обновлялось
        // только при следующем клике по чату.
        for (int i = 0; i < ui->chatsList->count(); ++i) {
            QListWidgetItem *item = ui->chatsList->item(i);
            int type = item->data(Qt::UserRole + 2).toInt();
            if (type == 0 && item->data(Qt::UserRole).toString() == uid) {
                indicatorManager->renameChat(uid, name);
                item->setIcon(circularAvatarIcon(uid, name));
                break;
            }
        }
    }
}

//удаление закрепление чатов
void MainWindow::showChatContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = ui->chatsList->itemAt(pos);
    if (!item) return;

    QString chatId = item->data(Qt::UserRole).toString();
    int type = item->data(Qt::UserRole + 2).toInt();
    if (type == -1) return; // нельзя удалять/закреплять "Группа"

    QMenu menu;
    QAction *deleteAction = menu.addAction("Удалить чат");
    QAction *pinAction;

    bool isPinned = storageManager->isChatPinned(chatId);
    if (isPinned) {
        pinAction = menu.addAction("Открепить чат");
    } else {
        pinAction = menu.addAction("Закрепить чат");
    }

    QAction *selected = menu.exec(ui->chatsList->mapToGlobal(pos));
    if (selected == deleteAction) {
        // Удаление
        if (storageManager->removeChat(chatId)) {
            delete item;
            if (currentActiveChat == chatId) {
                currentActiveChat = "Группа";
                currentChatPeerName = "";
                // переключиться на группу
                QList<QListWidgetItem*> items = ui->chatsList->findItems("Группа", Qt::MatchExactly);
                if (!items.isEmpty()) {
                    on_chatsList_itemClicked(items.first());
                } else {
                    ui->messageList->clear();
                }
            }
        } else {
            QMessageBox::warning(this, "Ошибка", "Не удалось удалить чат.");
        }
    } else if (selected == pinAction) {
        // Закрепление/открепление
        bool newPinned = !isPinned;
        if (storageManager->setChatPinned(chatId, newPinned)) {
            // Перезагружаем список чатов, чтобы обновить порядок
            // Проще всего перезагрузить чаты заново
            ui->chatsList->clear();
            // Добавить группу
            QListWidgetItem *groupItem = new QListWidgetItem("Группа");
            groupItem->setData(Qt::UserRole, "Группа");
            groupItem->setData(Qt::UserRole + 1, "Группа");
            groupItem->setData(Qt::UserRole + 2, -1);
            groupItem->setIcon(circularAvatarIcon("Группа", "Группа"));
            ui->chatsList->addItem(groupItem);
            // Загрузить чаты из БД через сигнал chatLoaded
            storageManager->loadChats();
        } else {
            QMessageBox::warning(this, "Ошибка", "Не удалось изменить статус закрепления.");
        }
    }
}

//оттенок закрепленного чата
void MainWindow::applyChatStyle(QListWidgetItem *item, const QString &chatId)
{
    if (storageManager->isChatPinned(chatId)) {
        item->setBackground(QBrush(QColor(64, 70, 75, 150))); // цвет
    } else {
        item->setBackground(QBrush()); // прозрачный (сброс)
    }
}

// Круглая иконка чата: кэшированное фото, либо цветной кружок с буквой
QIcon MainWindow::circularAvatarIcon(const QString &chatId, const QString &displayName) const
{
    const int size = 32;
    QPixmap source("cache_profiles/" + chatId + ".png");

    if (source.isNull()) {
        // Фолбэк: цветной кружок с первой буквой имени. Цвет берём из hash от
        // chatId — стабильно одинаковый для одного и того же чата при каждой
        // перерисовке, но разный между разными чатами.
        QPixmap placeholder(size, size);
        placeholder.fill(Qt::transparent);

        QPainter painter(&placeholder);
        painter.setRenderHint(QPainter::Antialiasing);

        QString seed = chatId.isEmpty() ? displayName : chatId;
        int hue = static_cast<int>(qHash(seed) % 360);
        QColor bgColor = QColor::fromHsv(hue, 130, 200);

        painter.setBrush(bgColor);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(0, 0, size, size);

        QString trimmedName = displayName.trimmed();
        QString letter = trimmedName.isEmpty() ? "?" : trimmedName.left(1).toUpper();
        QFont font = painter.font();
        font.setBold(true);
        font.setPixelSize(size / 2);
        painter.setFont(font);
        painter.setPen(Qt::white);
        painter.drawText(placeholder.rect(), Qt::AlignCenter, letter);

        return QIcon(placeholder);
    }

    QPixmap rounded(size, size);
    rounded.fill(Qt::transparent);
    QPainter painter(&rounded);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addEllipse(0, 0, size, size);
    painter.setClipPath(clip);
    painter.drawPixmap(0, 0, size, size, source.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));

    return QIcon(rounded);
}

//создание чата по пкм
void MainWindow::showPeerContextMenu(const QPoint &pos)
{
    QListWidget *list = qobject_cast<QListWidget*>(sender());
    if (!list) return;

    QListWidgetItem *item = list->itemAt(pos);
    if (!item) return;

    QString name = item->text();
    QByteArray uid = item->data(Qt::UserRole).toByteArray();
    QString uidStr = QString::fromUtf8(uid);

    QMenu menu;
    QAction *writeAction = menu.addAction("Написать личное сообщение");
    QAction *selected = menu.exec(list->mapToGlobal(pos));
    if (selected == writeAction) {
        // Проверяем, есть ли уже чат с этим UID
        bool chatExists = false;
        for (int i = 0; i < ui->chatsList->count(); ++i) {
            QListWidgetItem *chatItem = ui->chatsList->item(i);
            if (chatItem->data(Qt::UserRole).toString() == uidStr) {
                chatExists = true;
                // Переключаемся на этот чат
                ui->chatsList->setCurrentItem(chatItem);
                on_chatsList_itemClicked(chatItem);
                break;
            }
        }
        if (!chatExists) {
            // Создаём новый личный чат
            QListWidgetItem *chatItem = new QListWidgetItem(name);
            chatItem->setData(Qt::UserRole, uidStr);
            chatItem->setData(Qt::UserRole + 1, name);
            chatItem->setData(Qt::UserRole + 2, 0);
            chatItem->setIcon(circularAvatarIcon(uidStr, name));
            applyChatStyle(chatItem, uidStr); // учтёт закрепление (если есть)
            ui->chatsList->addItem(chatItem);
            storageManager->saveChatToFile(uidStr);
            // Переключаемся на него
            ui->chatsList->setCurrentItem(chatItem);
            on_chatsList_itemClicked(chatItem);
        }
    }
}