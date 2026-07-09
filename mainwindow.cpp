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
    setWindowTitle("Мой еле говорящий чадик");

    storageManager = new ChatStorageManager(this);

    localUniqueId = storageManager->getPersistentClientId(); // вместо QUuid::createUuid()


    // Подключаем сигнал: когда менеджер прочитает контакт с диска — UI добавит его на форму
    connect(storageManager, &ChatStorageManager::contactLoaded, this, [this](const QString &uid, const QString &name, const QString &ip) {
        Q_UNUSED(ip); // IP не используем, но он может пригодиться позже
        QListWidgetItem *item = new QListWidgetItem(name);
        item->setData(Qt::UserRole, uid); // сохраняем UID
        ui->contactsList->addItem(item);
    });

    // ШАГ 1. Автоматическая загрузка сохраненных контактов из файла через менеджер
    storageManager->loadContacts();

    // ШАГ 2. Автоматическая загрузка данных профиля из файла через менеджер
    // Передаем переменные по ссылке, менеджер сам заполнит их данными из файла profile.txt
    storageManager->loadProfile(myNickname, myAvatarFullPath, myAvatarFileName, myAboutMe);

    // Если профиль успешно прочитан, приветствуем пользователя в логе
    if (!myNickname.isEmpty()) {
        appendToLog(QString::fromUtf8("Система"),
                    QString::fromUtf8("Профиль автоматически загружен! Ваш ник: ") + myNickname, "");
    }

    // === ИНИЦИАЛИЗАЦИЯ И СВЯЗЫВАНИЕ СЕТЕВОГО МЕНЕДЖЕРА ===
    networkManager = new ChatNetworkManager(this);

    // 1. Ловим системные логи и пишем их на экран
    connect(networkManager, &ChatNetworkManager::systemLogMessage, this, [this](const QString &sender, const QString &message) {
        appendToLog(sender, message, "");
    });


    // 2. Ловим входящие сообщения из сети
    connect(networkManager, &ChatNetworkManager::messageReceived, this, [this](const QString &finalChatKey, const QString &logSender, const QString &messageText) {

        if (ui->chatsList->findItems(finalChatKey, Qt::MatchExactly).isEmpty()) {
            ui->chatsList->addItem(new QListWidgetItem(finalChatKey));
            storageManager->saveChatToFile(finalChatKey);
        }

        storageManager->writeMessageToFile(finalChatKey, logSender, messageText);

        if (currentActiveChat.trimmed() == finalChatKey.trimmed()) {
            appendToLog(logSender, messageText, "");
        } else {
            qDebug() << "UI: Чат свернут. Сообщение ушло в файл истории:" << finalChatKey;
        }
    });

    // 3. Ловим изменения в Онлайне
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
    });

    // ==== НОВЫЙ CONNECT ДЛЯ ПРОФИЛЯ ====
    connect(networkManager, &ChatNetworkManager::profileReceived,
            this, &MainWindow::onProfileReceived);

    // ОДНОЙ СТРОЧКОЙ ЗАПУСКАЕМ ВСЮ СЕТЬ
    networkManager->startNetwork(myNickname, localUniqueId);


    // === АВТОМАТИЧЕСКАЯ ЗАГРУЗКА ЧАТОВ ИЗ ФАЙЛА ПРИ СТАРТЕ ===
    // 1. Общая группа должна быть на экране всегда по умолчанию
    if (ui->chatsList->findItems(QString::fromUtf8("Группа"), Qt::MatchExactly).isEmpty()) {
        ui->chatsList->addItem(new QListWidgetItem(QString::fromUtf8("Группа")));
    }

    // 2. Настраиваем связь: когда менеджер прочитает имя чата с диска -> UI добавит его в список чатов
    connect(storageManager, &ChatStorageManager::chatLoaded, this, [this](const QString &chatName) {
        if (ui->chatsList->findItems(chatName, Qt::MatchExactly).isEmpty()) {
            ui->chatsList->addItem(new QListWidgetItem(chatName));
        }
    });

    // 3. Даем команду менеджеру выгрузить чаты! ОДНА СТРОЧКА вместо целого цикла!
    storageManager->loadChats();

    // Устанавливаем фокус по умолчанию на Группу
    currentChatPeerName = "";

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

    // Определяем, является ли текущий чат групповой беседой
    QStringList members = storageManager->getGroupMembers(this->currentActiveChat);
    bool isGroup = !members.isEmpty(); // если есть участники – это группа

    // Если чат – "Группа" (общий), то это не группа в смысле "Беседа", а отдельный тип
    if (this->currentActiveChat == "Группа" || this->currentActiveChat == "Grup") {
        isGroup = false; // чтобы не слать как беседу
        members.clear();
    }

    // Отправляем в сеть с явными параметрами
    networkManager->sendMessage(this->currentActiveChat, message, isGroup, members);

    // Сохраняем чат в файл (если он новый)
    if (isGroup) {
        storageManager->saveGroupChatToFile(this->currentActiveChat, members);
    } else {
        // Для личных чатов и "Группа" – сохраняем как личный (saveChatToFile пропускает "Группа")
        storageManager->saveChatToFile(this->currentActiveChat);
    }

    // Пишем в историю и выводим на экран
    storageManager->writeMessageToFile(this->currentActiveChat, QStringLiteral("Вы"), message);
    appendToLog(QStringLiteral("Вы"), message, "");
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

    // достаем ID из элемента и создаем чат
    QByteArray peerId = item->data(Qt::UserRole).toByteArray();
    QString peerName = item->text();

    if (ui->chatsList->findItems(peerName, Qt::MatchExactly).isEmpty()) {
        ui->chatsList->addItem(new QListWidgetItem(peerName));
        storageManager->saveChatToFile(peerName);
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
    networkManager->requestProfileFromPeer(name);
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
    QString chatName = item->text();

    // Защита от повторного клика по тому же чату
    if (currentActiveChat == chatName) return;

    // Просто переключаем глобальные переменные фокуса
    currentActiveChat = chatName;
    currentChatPeerName = (chatName == "Grup" || chatName == QString::fromUtf8("Группа")) ? "" : chatName;

    qDebug() << "========================================";
    qDebug() << "🔄 КЛИК ПО ЧАТУ. Фокус переключен на:" << currentActiveChat;

    // Очищаем экран — подготовка к выводу новой истории
    ui->messageList->clear();

    // ФАЙЛОВАЯ ВЫГРУЗКА ИСТОРИИ
    // Формируем имя файла, например: history_Группа.txt
    QFile historyFile("history_" + chatName + ".txt");

    // Проверяем, существует ли файл истории. Если нет — просто открываем пустой экран
    if (!historyFile.exists()) {
        qDebug() << "📂 Файл истории" << historyFile.fileName() << "еще не создан. Открываем пустой диалог.";
        qDebug() << "========================================";
        return;
    }

    // Открываем файл строго в режиме только для чтения (ReadOnly) и как текстовый (Text)
    if (historyFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&historyFile);
        int loadedLinesCount = 0;

        // Построчно читаем файл до самого конца
        while (!in.atEnd()) {
            QString line = in.readLine().trimmed();
            if (line.isEmpty()) continue; // Пропускаем пустые строки, если они есть

            // Наш формат записи в файле: Отправитель:Текст_сообщения
            // Ищем индекс первого двоеточия, чтобы аккуратно разделить автора и сообщение
            int colonIndex = line.indexOf(":");
            if (colonIndex != -1) {
                QString fileSender  = line.left(colonIndex);
                QString messageText = line.mid(colonIndex + 1);

                // Выводим сообщение на экран!
                // Пока передаем пустую строку вместо аватарки для надежности парсинга txt
                appendToLog(fileSender, messageText, "");
                loadedLinesCount++;
            }
        }
        historyFile.close();
        qDebug() << "📂 Успешно загружено" << loadedLinesCount << "строк истории из файла" << historyFile.fileName();
    } else {
        qDebug() << "❌ ОШИБКА ФАЙЛА: Не удалось открыть файл истории для чтения:" << historyFile.errorString();
    }
    qDebug() << "========================================";
}


void MainWindow::on_chat_pushButton_clicked()
{
    CreateChat dialog(this);

    if (dialog.exec() == QDialog::Accepted) {
        QString newChatName = dialog.getChatName();
        QList<SelectedUser> participants = dialog.getSelectedContacts();

        // Формируем список только имён для сохранения в структуру
        QStringList memberNames;
        for (const SelectedUser &user : participants) {
            memberNames.append(user.name);
        }

        // Обязательно добавляем СЕБЯ в список участников этой беседы
        if (!myNickname.isEmpty() && !memberNames.contains(myNickname)) {
            memberNames.append(myNickname);
        }

        // 1. Сохраняем структуру беседы в chats.txt
        storageManager->saveGroupChatToFile(newChatName, memberNames);

        // 2. Искусственно вызываем добавление имени беседы в ваш UI (в список чатов tabs widget)
        // Обычно у вас там стоит ui->chatsListWidget->addItem(newChatName);
        // Вызовите ваш стандартный метод добавления чата на форму:
        ui->chatsList->addItem(newChatName);

        // 3. Создаем стартовую запись в истории этой беседы
        storageManager->writeMessageToFile(newChatName, "Система", "Вы создали беседу '" + newChatName + "'");

        qDebug() << "✅ Беседа успешно создана локально и добавлена в UI:" << newChatName;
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
    // Обновляем имя в файле контактов
    if (storageManager->updateContactName(uid, name)) {
        // Обновляем элемент в списке контактов
        for (int i = 0; i < ui->contactsList->count(); ++i) {
            QListWidgetItem *item = ui->contactsList->item(i);
            if (item->data(Qt::UserRole).toString() == uid) {
                item->setText(name);
                break;
            }
        }
    }

    // (Опционально) можно обновить кэш "О себе" или что-то ещё
    // Аватарка уже сохранена в saveFriendProfileData, путь вычисляется по uid
}