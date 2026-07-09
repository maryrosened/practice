#include "chatnetworkmanager.h"

ChatNetworkManager::ChatNetworkManager(QObject *parent)
    : QObject{parent}
{
    // Инициализируем объекты (в конструкторе пока просто выделяем память)
    TcpServer = new QTcpServer(this);
    udpRadarSocket = new QUdpSocket(this);
    broadcastTimer = new QTimer(this);
    cleanupTimer = new QTimer(this);

    // Связываем внутренние сигналы сокетов и таймеров с методами менеджера
    connect(TcpServer, &QTcpServer::newConnection, this, &ChatNetworkManager::onNewTcpConnection);
    connect(udpRadarSocket, &QUdpSocket::readyRead, this, &ChatNetworkManager::readRadarSignal);
    connect(broadcastTimer, &QTimer::timeout, this, &ChatNetworkManager::sendRadarSignal);
    connect(cleanupTimer, &QTimer::timeout, this, &ChatNetworkManager::slotCleanupOfflineUsers);
}

ChatNetworkManager::~ChatNetworkManager()
{
    if (broadcastTimer) broadcastTimer->stop();
    if (cleanupTimer) cleanupTimer->stop();

    if (TcpServer && TcpServer->isListening()) {
        TcpServer->close();
    }

    for (QTcpSocket *socket : authenticatedPeers) {
        if (socket && socket->state() == QAbstractSocket::ConnectedState) {
            socket->disconnectFromHost();
        }
    }
    authenticatedPeers.clear();
    qDebug() << "🔌 СЕТЬ: Менеджер сети успешно уничтожен, все порты освобождены.";
}

void ChatNetworkManager::startNetwork(const QString &nickname, const QByteArray &uid)
{
    // Запоминаем ник и UUID локального пользователя внутри сети
    myNickname = nickname;
    localUniqueId = uid;

    // 1. Инициализируем сокеты и таймеры (выделяем память)
    TcpServer = new QTcpServer(this);
    udpRadarSocket = new QUdpSocket(this);
    broadcastTimer = new QTimer(this);
    cleanupTimer = new QTimer(this);

    // 2. Настраиваем внутренние сетевые коннекты менеджера
    connect(TcpServer, &QTcpServer::newConnection, this, &ChatNetworkManager::onNewTcpConnection);
    connect(udpRadarSocket, &QUdpSocket::readyRead, this, &ChatNetworkManager::readRadarSignal);
    connect(broadcastTimer, &QTimer::timeout, this, &ChatNetworkManager::sendRadarSignal);
    connect(cleanupTimer, &QTimer::timeout, this, &ChatNetworkManager::slotCleanupOfflineUsers);

    // 3. Привязываем UDP-радар к порту
    udpRadarSocket->bind(broadcastPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);

    // 4. Настраиваем интервалы таймеров
    broadcastTimer->setInterval(broadcastInterval);

    // Ищем доступные физические сетевые карты компьютера
    updateNetworkAddresses();

    // 5. Автоматический запуск TCP-сервера с поддержкой тестов на 1 ПК
    int myWorkingPort = fixedTcpPort;
    if (myNickname == QString::fromUtf8("Анчоус")) {
        myWorkingPort = fixedTcpPort;
    } else if (!myNickname.isEmpty()) {
        myWorkingPort = fixedTcpPort + 1;
    }

    if (!TcpServer->listen(QHostAddress::AnyIPv4, myWorkingPort)) {
        // Если порт жестко занят, ОС выдаст любой свободный
        TcpServer->listen(QHostAddress::AnyIPv4, 0);
        emit systemLogMessage(QString::fromUtf8("Система"),
                              QString::fromUtf8("Ошибка запуска фиксированного порта. Выделен порт: ") + QString::number(TcpServer->serverPort()));
    } else {
        qDebug() << "TCP-сервер успешно слушает порт:" << TcpServer->serverPort();
    }

    // 6. Запускаем фоновые таймеры
    broadcastTimer->start();
    cleanupTimer->start(4000); // Раз в 4 секунды проверяем, кто ушел из сети

    // Сигнализируем главному окну, что сеть успешно поднята!
    emit systemLogMessage(QString::fromUtf8("Система"),
                          QString::fromUtf8("Чат автоматически запущен. Ищем собеседников..."));
}

void ChatNetworkManager::updateNickname(const QString &newNickname) {
    myNickname = newNickname; // Сеть перезаписывает имя в своей памяти
}

void ChatNetworkManager::sendMessage(const QString &activeChat, const QString &message,
                                     bool isGroup, const QStringList &members)
{
    QString senderName = myNickname.isEmpty() ? "Аноним" : myNickname;
    QString messageUniqueId = QString::fromUtf8(localUniqueId) + "_" + QDateTime::currentDateTime().toString("yyyyMMddhhmmsszzz");

    QString packetText;

    if (isGroup) {
        // Беседа
        QString membersStr = members.join(",");
        QString targetWithMembers = activeChat + ":" + membersStr;
        packetText = QString("%1;БЕСЕДА;%2;%3;%4\n")
                         .arg(senderName)
                         .arg(targetWithMembers)
                         .arg(message)
                         .arg(messageUniqueId);

        QByteArray packetData = packetText.toUtf8();
        // Отправляем всем участникам (кроме себя, себя в списке сокетов нет)
        for (QTcpSocket *socket : authenticatedPeers) {
            if (socket && socket->state() == QAbstractSocket::ConnectedState) {
                QString peerName = socket->property("peerName").toString();
                if (members.contains(peerName)) {
                    socket->write(packetData);
                }
            }
        }
    }
    else if (activeChat == "Группа" || activeChat == "Grup") {
        // Старый общий чат
        packetText = QString("%1;ГРУППА;Группа;%2;%3\n")
                         .arg(senderName)
                         .arg(message)
                         .arg(messageUniqueId);
        QByteArray packetData = packetText.toUtf8();
        for (QTcpSocket *socket : authenticatedPeers) {
            if (socket && socket->state() == QAbstractSocket::ConnectedState) {
                socket->write(packetData);
            }
        }
    }
    else {
        // Личное сообщение
        packetText = QString("%1;ЛИЧНО;%2;%3;%4\n")
                         .arg(senderName)
                         .arg(activeChat)
                         .arg(message)
                         .arg(messageUniqueId);
        QByteArray packetData = packetText.toUtf8();
        bool found = false;
        for (QTcpSocket *socket : authenticatedPeers) {
            if (socket && socket->property("peerName").toString() == activeChat) {
                if (socket->state() == QAbstractSocket::ConnectedState) {
                    socket->write(packetData);
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            offlineBuffer[activeChat].append(packetText);
        }
    }
}

void ChatNetworkManager::onNewTcpConnection()
{
    while (TcpServer->hasPendingConnections()) {
        QTcpSocket *incomingSocket = TcpServer->nextPendingConnection();
        if (!incomingSocket) continue;

        // Связываем сигналы сокета с методами СЕТЕВОГО МЕНЕДЖЕРА (а не главного окна)
        connect(incomingSocket, &QTcpSocket::readyRead, this, &ChatNetworkManager::onTcpReadyRead);
        connect(incomingSocket, &QTcpSocket::disconnected, this, &ChatNetworkManager::onTcpDisconnected);

        // Добавляем сокет в наш внутренний сетевой пул
        authenticatedPeers.append(incomingSocket);

        // сигнал MainWindow само выведет эту строчку в лог!
        emit systemLogMessage(QString::fromUtf8("Система"),
                              QString::fromUtf8("Установлен новый надежный TCP-канал связи."));
    }
}

void ChatNetworkManager::onTcpReadyRead()
{
    QTcpSocket *senderSocket = qobject_cast<QTcpSocket*>(sender());
    if (!senderSocket) return;

    while (senderSocket->canReadLine()) {
        QByteArray rawLine = senderSocket->readLine().trimmed();
        QString incomingText = QString::fromUtf8(rawLine);
        if (incomingText.isEmpty()) continue;

        QStringList parts = incomingText.split(";");
        // Базовая проверка: в любом корректном пакете должно быть минимум 5 частей
        if (parts.size() < 5) continue;

        // Эти два поля одинаковы и для сообщений, и для профиля
        QString senderName = parts[0].trimmed();
        QString chatType   = parts[1].trimmed(); // БЕСЕДА, ЛИЧНО или PROFILE

        if (chatType == "REQ_PROFILE") {
            qDebug() << "🎯 СЕТЬ: У нас попросили актуальный профиль. Отправляем обратно...";
            sendMyProfileToPeer(senderSocket); // Отвечаем сокету
            continue; // Переходим к следующей строке в буфере сокета
        }

        if (chatType == "PROFILE") {
            // Согласно методу sendMyProfileToPeer:
            // parts[0] = Ник
            // parts[1] = PROFILE
            // parts[2] = О себе
            // parts[3] = Картинка Base64
            // parts[4] = UID пользователя

            QString friendAboutMe = parts[2].trimmed(); // Теперь тут строго "О себе"!
            QString base64Data    = parts[3].trimmed(); // Тут строго картинка
            QString friendUID     = parts[4].trimmed(); // Тут строго UID

            qDebug() << "📥 СЕТЬ: Получен профиль от" << senderName << "Описание:" << friendAboutMe;

            QDir dir;
            if (!dir.exists("cache_profiles")) dir.mkdir("cache_profiles");

            QByteArray avatarBytes = QByteArray::fromBase64(base64Data.toUtf8());
            QFile friendAvatarFile("cache_profiles/" + friendUID + ".png");
            if (friendAvatarFile.open(QIODevice::WriteOnly)) {
                friendAvatarFile.write(avatarBytes);
                friendAvatarFile.close();
            }

            // Сохраняем в единую базу правильные данные
            storageManager->saveFriendProfileData(friendUID, senderName, friendAboutMe);

            continue; // Профиль обработан, читаем следующую строку
        }

        // Сюда программа дойдет, ТОЛЬКО если chatType НЕ равен "PROFILE"
        QString targetChat     = parts[2].trimmed();
        QByteArray msgSenderId = parts[4].toUtf8().trimmed();

        // Сборка текста сообщения (на случай, если пользователь сам ввел символ ';')
        QStringList messageParts = parts.mid(3);
        messageParts.removeLast(); // Удаляем ID сообщения из хвоста текста
        QString messageText = messageParts.join(";");

        // Отфильтровываем свои собственные сообщения (на случай, если они вернутся)
        if (msgSenderId == localUniqueId) continue;

        // Фильтр дублей (защита от локальных и сетевых повторов)
        if (processedMsgIds.contains(msgSenderId)) continue;
        processedMsgIds.append(msgSenderId);
        if (processedMsgIds.size() > 50) processedMsgIds.removeFirst(); // достаточно 50 ID

        senderSocket->setProperty("peerName", senderName);

        QString finalChatKey;
        QString logSender;

        // ====================================================================
        // ВОССТАНОВЛЕННАЯ ЛОГИКА РАСПРЕДЕЛЕНИЯ КЛЮЧЕЙ И ОТПРАВКИ СИГНАЛА В UI
        // ====================================================================

        // 1. Если пришло сообщение из созданной беседы
        if (chatType == "БЕСЕДА") {
            QString chatName = targetChat;
            QStringList members;

            if (targetChat.contains(":")) {
                QStringList chatParts = targetChat.split(":");
                chatName = chatParts[0].trimmed();
                members = chatParts[1].split(",");
            }

            finalChatKey = chatName;
            logSender = senderName + QStringLiteral(" [Беседа]");

            if (!members.isEmpty()) {
                storageManager->saveGroupChatToFile(chatName, members);
            }
        }
        // 2. Если пришло сообщение из старого общего чата "Группа"
        else if (chatType == "ГРУППА" || targetChat == "Группа" || targetChat == "Grup") {
            finalChatKey = QStringLiteral("Группа");
            logSender = senderName + QStringLiteral(" [Группа]");
        }
        // 3. Личное сообщение (ЛИЧНО)
        else {
            finalChatKey = senderName; // Ключ чата — имя написавшего
            logSender = senderName + QStringLiteral(" [Лично]");
        }

        // ВАЖНО: Выстреливаем сигналом наружу, чтобы MainWindow вывел сообщение на экран!
        emit messageReceived(finalChatKey, logSender, messageText);
        // ====================================================================
    }
}

void ChatNetworkManager::onTcpDisconnected()
{
    // Определяем, какой именно сокет разорвал соединение
    QTcpSocket *senderSocket = qobject_cast<QTcpSocket*>(sender());
    if (!senderSocket) return;

    // Достаем имя друга из кармашка сокета
    QString peerName = senderSocket->property("peerName").toString();
    if (peerName.isEmpty()) {
        peerName = QString::fromUtf8("Кто-то");
    }

    // ВЫСТРЕЛИВАЕМ СИГНАЛОМ: Сообщаем главному окну, что пользователя нужно проводить из чата
    emit systemLogMessage(QString::fromUtf8("Система"),
                          peerName + QString::fromUtf8(" покинул сеть. Канал связи закрыт."));

    // Удаляем сокет из нашего внутреннего сетевого пула менеджера
    authenticatedPeers.removeAll(senderSocket);

    // Безопасно удаляем сам объект сокета из оперативной памяти
    senderSocket->deleteLater();
}

void ChatNetworkManager::sendRadarSignal()
{
    // Защита: если наш TCP-сервер почему-то не слушает сеть, радар молчит
    if (!TcpServer || !TcpServer->isListening()) return;

    // Защита: если пользователь ещё не ввёл никнейм, не заявляем о себе
    if (myNickname.isEmpty()) return;

    // Формируем пинг-строку: chat_ping:Имя;Порт;ID
    QString pingMessage = QString("chat_ping:%1;%2;%3")
                              .arg(myNickname)
                              .arg(fixedTcpPort)
                              .arg(QString::fromUtf8(localUniqueId));

    QByteArray datagram = pingMessage.toUtf8();

    // Рассылаем пакет по всем доступным физическим сетевым картам компьютера
    for (const QHostAddress &address : realBroadcastAddresses) {
        udpRadarSocket->writeDatagram(datagram, address, broadcastPort);
    }
}

void ChatNetworkManager::readRadarSignal()
{
    while (udpRadarSocket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(udpRadarSocket->pendingDatagramSize());
        QHostAddress senderIp;

        udpRadarSocket->readDatagram(datagram.data(), datagram.size(), &senderIp);

        if (senderIp.protocol() == QAbstractSocket::IPv6Protocol) {
            bool success;
            quint32 ipv4 = senderIp.toIPv4Address(&success);
            if (success) senderIp = QHostAddress(ipv4);
        }

        QString message = QString::fromUtf8(datagram);

        if (message.startsWith("chat_ping:")) {
            QString dataStr = message.mid(10);
            QStringList parts = dataStr.split(";");
            if (parts.size() < 3) continue;

            // Очищаем строки от невидимых пробелов на краях (.trimmed())
            QString peerName  = parts[0].trimmed();
            int peerTcpPort   = parts[1].toInt();
            QByteArray peerId = parts[2].toUtf8().trimmed();

            if (peerId == localUniqueId) continue;

            // === КЛАССИЧЕСКИЙ СЕТЕВОЙ МОНИТОРИНГ ОНЛАЙНА ===
            if (onlinePeers.contains(peerId)) {
                onlinePeers[peerId].lastSeen = QDateTime::currentDateTime();

                if (onlinePeers[peerId].name != peerName) {
                    onlinePeers[peerId].name = peerName;

                    // ВЫСТРЕЛИВАЕМ СИГНАЛОМ: Пользователь в сети изменил свой ник!
                    emit peerOnlineChanged(peerId, peerName, senderIp, true);
                }
            }
            else {
                // Запоминаем данные пользователя в чистую подкапотную структуру (БЕЗ QListWidgetItem)
                PeerInfo info;
                info.name = peerName;
                info.ip = senderIp;
                info.port = peerTcpPort;
                info.lastSeen = QDateTime::currentDateTime();
                onlinePeers[peerId] = info;

                // ВЫСТРЕЛИВАЕМ СИГНАЛАМИ НАРУЖУ: Пускай MainWindow само рисует его на экране!
                emit peerOnlineChanged(peerId, peerName, senderIp, true);
                emit systemLogMessage(QString::fromUtf8("Система"),
                                      QString::fromUtf8("Пользователь %1 обнаружен в сети.").arg(peerName));
            }

            // === НАДЕЖНОЕ ПОДКЛЮЧЕНИЕ ПО TCP ===
            bool alreadyConnected = false;
            for (QTcpSocket *socket : authenticatedPeers) {
                if (socket->property("peerId").toByteArray() == peerId) {
                    alreadyConnected = true;
                    break;
                }
            }

            if (!alreadyConnected && peerTcpPort > 0) {
                QTcpSocket *newClientSocket = new QTcpSocket(this);
                newClientSocket->setProperty("peerId", peerId);
                newClientSocket->setProperty("peerName", peerName);

                // Коннектим к методам СЕТЕВОГО МЕНЕДЖЕРА
                connect(newClientSocket, &QTcpSocket::readyRead, this, &ChatNetworkManager::onTcpReadyRead);
                connect(newClientSocket, &QTcpSocket::disconnected, this, &ChatNetworkManager::onTcpDisconnected);

                // Выгрузка оффлайн-буфера при успешном коннекте
                connect(newClientSocket, &QTcpSocket::connected, this, [this, newClientSocket, peerName]() {
                    qDebug() << "🔌 СЕТЬ: TCP-канал успешно открыт с" << peerName << ". Проверяем почту...";
                    if (offlineBuffer.contains(peerName) && !offlineBuffer[peerName].isEmpty()) {
                        for (const QString &oldPacket : offlineBuffer[peerName]) {
                            newClientSocket->write(oldPacket.toUtf8());
                            newClientSocket->flush();
                        }
                        offlineBuffer[peerName].clear();
                        qDebug() << "🔌 СЕТЬ: Все отложенные сообщения успешно доставлены.";
                    }
                });

                newClientSocket->connectToHost(senderIp, peerTcpPort);
                authenticatedPeers.append(newClientSocket);
            }
        }
    }
}

// Функция автоматической очистки ушедших из сети
void ChatNetworkManager::slotCleanupOfflineUsers()
{
    QDateTime now = QDateTime::currentDateTime();
    QList<QByteArray> keys = onlinePeers.keys();

    for (const QByteArray& id : keys) {
        // Если от пользователя не было вестей больше 6 секунд — удаляем
        if (onlinePeers[id].lastSeen.secsTo(now) > 6) {
            QString name = onlinePeers[id].name;
            QHostAddress ip = onlinePeers[id].ip;

            // Удаляем из внутренней подкапотной памяти сети
            onlinePeers.remove(id);

            // Сообщаем главному окну, чтобы убрало его из UI-списка
            emit peerOnlineChanged(id, name, ip, false); // isOnline = false
            emit systemLogMessage(QString::fromUtf8("Система"),
                                  QString::fromUtf8("Пользователь %1 покинул сеть.").arg(name));
        }
    }
}

// Поиск доступных сетевых карт
void ChatNetworkManager::updateNetworkAddresses()
{
    realBroadcastAddresses.clear();

    // Получаем список абсолютно всех сетевых плат на компьютере
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();

    for (const QNetworkInterface &interface : interfaces) {
        // Проверяем только активные (работающие) сетевые карты
        if (interface.flags().testFlag(QNetworkInterface::IsUp) &&
            interface.flags().testFlag(QNetworkInterface::CanBroadcast)) {

            const QList<QNetworkAddressEntry> entries = interface.addressEntries();
            for (const QNetworkAddressEntry &entry : entries) {
                QHostAddress bAddress = entry.broadcast();

                // Если адрес существует и это не внутренний LocalHost
                if (bAddress != QHostAddress::Null && entry.ip() != QHostAddress::LocalHost) {
                    realBroadcastAddresses.append(bAddress);
                }
            }
        }
    }
}

// Версия 1: Отправка профиля в конкретный сокет (при подключении)
void ChatNetworkManager::sendMyProfileToPeer(QTcpSocket *socket)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) return;

    // Читаем актуальный статус "О себе" прямо из файла профиля
    QString tempNick, tempAvatarPath, tempAvatarName, localAboutMe = "Всем привет!";

    QFile profileFile("profile.txt");
    if (profileFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&profileFile);
        if (!in.atEnd()) in.readLine(); // Пропускаем ник
        if (!in.atEnd()) in.readLine(); // Пропускаем аватар
        if (!in.atEnd()) localAboutMe = in.readLine().trimmed(); // Читаем "О себе"
        profileFile.close();
    }

    QFile avatarFile("my_avatar.png");
    QString base64Avatar = "";
    if (avatarFile.open(QIODevice::ReadOnly)) {
        base64Avatar = avatarFile.readAll().toBase64();
        avatarFile.close();
    }

    QString packetText = QString("%1;PROFILE;%2;%3;%4\n")
                             .arg(myNickname)
                             .arg(localAboutMe) // Используем считанный статус
                             .arg(base64Avatar)
                             .arg(QString(localUniqueId));

    socket->write(packetText.toUtf8());
}

// Версия 2: Глобальная рассылка ВСЕМ друзьям онлайн (вызывается при сохранении профиля)
void ChatNetworkManager::broadcastMyProfile()
{
    qDebug() << "📢 СЕТЬ: Рассылаем обновленный профиль всем подключенным друзьям...";
    for (QTcpSocket *socket : authenticatedPeers) {
        sendMyProfileToPeer(socket);
    }
}

void ChatNetworkManager::requestProfileFromPeer(const QString &peerName)
{
    // Ищем сокет друга и шлем ему команду REQ_PROFILE
    for (QTcpSocket *socket : authenticatedPeers) {
        if (socket && socket->property("peerName").toString() == peerName) {
            if (socket->state() == QAbstractSocket::ConnectedState) {
                QString packetText = QString("%1;REQ_PROFILE;;;\n").arg(myNickname);
                socket->write(packetText.toUtf8());
                break;
            }
        }
    }
}