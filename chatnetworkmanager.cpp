#include "chatnetworkmanager.h"

ChatNetworkManager::ChatNetworkManager(QObject *parent)
    : QObject{parent}
{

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
    qDebug() << " СЕТЬ: Менеджер сети успешно уничтожен, все порты освобождены.";
}

void ChatNetworkManager::startNetwork(const QString &nickname, const QByteArray &uid)
{
    myNickname = nickname;
    localUniqueId = uid;

    //если ключей еще нет - генерируем
    if (!storageManager || !storageManager->loadKxKeyPair(myKxPub, myKxPriv)) {
        KeyExchange::generateKeyPair(myKxPub, myKxPriv);
        if (storageManager) storageManager->saveKxKeyPair(myKxPub, myKxPriv);
    }

    TcpServer = new QTcpServer(this);
    udpRadarSocket = new QUdpSocket(this);
    broadcastTimer = new QTimer(this);
    cleanupTimer = new QTimer(this);

    connect(TcpServer, &QTcpServer::newConnection, this, &ChatNetworkManager::onNewTcpConnection);
    connect(udpRadarSocket, &QUdpSocket::readyRead, this, &ChatNetworkManager::readRadarSignal);
    connect(broadcastTimer, &QTimer::timeout, this, &ChatNetworkManager::sendRadarSignal);
    connect(cleanupTimer, &QTimer::timeout, this, &ChatNetworkManager::slotCleanupOfflineUsers);

    udpRadarSocket->bind(broadcastPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    broadcastTimer->setInterval(broadcastInterval);

    updateNetworkAddresses();

    // Пытаемся занять стандартный порт. Если занят — ОС выделит любой свободный.
    if (!TcpServer->listen(QHostAddress::AnyIPv4, fixedTcpPort)) {
        TcpServer->listen(QHostAddress::AnyIPv4, 0);
        emit systemLogMessage(QString::fromUtf8("Система"),
                              QString::fromUtf8("Порт %1 занят, выделен случайный: %2")
                                  .arg(fixedTcpPort)
                                  .arg(TcpServer->serverPort()));
    } else {
        qDebug() << "TCP-сервер слушает порт:" << TcpServer->serverPort();
    }

    broadcastTimer->start();
    cleanupTimer->start(500); // раз в 0.5 секунды проверяем, кто ушёл из сети

    emit systemLogMessage(QString::fromUtf8("Система"),
                          QString::fromUtf8("Чат автоматически запущен. Ищем собеседников..."));
}

void ChatNetworkManager::updateNickname(const QString &newNickname) {
    myNickname = newNickname; // Сеть перезаписывает имя в своей памяти
}

// Формат пакета сообщения одинаковый для всех трёх типов чата:
//   sender;TYPE;target;msgId;senderId;message
// message всегда идёт последним полем и собирается из "хвоста" через join(";"),
// поэтому даже если бы в нём оказался ';', индексы предыдущих полей не съедут
// (на входе UI всё равно запрещает ';' — см. ProtocolUtils::containsForbiddenChars).
void ChatNetworkManager::sendMessage(const QString &chatId, const QString &message,
                                     bool isGroup, const QStringList &memberUids)
{
    QString senderName = myNickname.isEmpty() ? "Аноним" : myNickname;
    QString senderIdStr = QString::fromUtf8(localUniqueId);
    QString msgId = senderIdStr + "_" + QDateTime::currentDateTime().toString("yyyyMMddhhmmsszzz");

    if (isGroup) {
        // 1. Групповой ключ
        QByteArray groupKey = groupKeys.value(chatId);
        if (groupKey.isEmpty()) {
            if (storageManager) {
                groupKey = storageManager->loadGroupKey(chatId);
                if (!groupKey.isEmpty()) {
                    groupKeys[chatId] = groupKey;
                    qDebug() << "СЕТЬ: групповой ключ для" << chatId << "загружен из БД";
                }
            }
        }
        if (groupKey.isEmpty()) {
            groupKey = generateGroupKey();
            groupKeys[chatId] = groupKey;
            if (storageManager) {
                storageManager->saveGroupKey(chatId, groupKey);
            }
            qDebug() << "СЕТЬ: сгенерирован новый групповой ключ для" << chatId;

            // Рассылаем ключ всем участникам (кроме себя) – через имеющиеся соединения
            QString myUidStr = QString::fromUtf8(localUniqueId);
            for (QTcpSocket *socket : authenticatedPeers) {
                if (!socket || socket->state() != QAbstractSocket::ConnectedState) continue;
                QByteArray peerId = socket->property("peerId").toByteArray();
                QString peerIdStr = QString::fromUtf8(peerId);
                if (memberUids.contains(peerIdStr) && peerIdStr != myUidStr) {
                    sendGroupKeyToPeer(peerIdStr, chatId, groupKey);
                }
            }
        }

        // 2. Шифруем сообщение
        QByteArray iv = KuznyechikWrapper::randomIv();
        QByteArray encryptedMsg = KuznyechikWrapper::encrypt(message.toUtf8(), groupKey, iv);
        QString encryptedMsgBase64 = QString::fromLatin1((iv + encryptedMsg).toBase64());

        QString packetText = QString("%1;GROUP_MSG_ENC;%2;%3;%4;%5\n")
                                 .arg(senderName)
                                 .arg(chatId)
                                 .arg(msgId)
                                 .arg(senderIdStr)
                                 .arg(encryptedMsgBase64);

        // 3. Отправляем всем участникам, с кем есть соединение (как в старой версии)
        QSet<QString> delivered;
        for (QTcpSocket *socket : authenticatedPeers) {
            if (!socket || socket->state() != QAbstractSocket::ConnectedState) continue;
            QByteArray peerId = socket->property("peerId").toByteArray();
            QString peerIdStr = QString::fromUtf8(peerId);
            if (memberUids.contains(peerIdStr)) {
                socket->write(packetText.toUtf8());
                delivered.insert(peerIdStr);
            }
        }

        // 4. Для недоставленных – в офлайн-буфер
        QString myUidStr = QString::fromUtf8(localUniqueId);
        for (const QString &memberUid : memberUids) {
            if (memberUid != myUidStr && !delivered.contains(memberUid)) {
                offlineBuffer[memberUid].append(packetText);
            }
        }

        qDebug() << "=== ОТПРАВКА В БЕСЕДУ ===";
        qDebug() << "chatId:" << chatId << "участники:" << memberUids;
        qDebug() << "есть ли ключ в кэше?" << groupKeys.contains(chatId);
        if (storageManager) {
            qDebug() << "есть ли ключ в БД?" << !storageManager->loadGroupKey(chatId).isEmpty();
        } else {
            qDebug() << "есть ли ключ в БД? нет менеджера";
        }

        return;

    } else if (chatId == "Группа" || chatId == "Grup") {
        // Общий чат

        qDebug() << "Отправка в Группу, живых пиров:" << authenticatedPeers.size();
        for (QTcpSocket *socket : authenticatedPeers) {
            qDebug() << "  пир:" << socket->property("peerName").toString()
                << "состояние:" << socket->state();
        }

        QString packetText = QString("%1;ГРУППА;Группа;%2;%3;%4\n")
                                 .arg(senderName, msgId, senderIdStr, message);
        // Отправляем всем
        for (QTcpSocket *socket : authenticatedPeers) {
            if (socket && socket->state() == QAbstractSocket::ConnectedState) {
                socket->write(packetText.toUtf8());
            }
        }
    } else {
        // Личный чат: chatId — это UID собеседника
        QByteArray sessionKey = storageManager ? storageManager->getSessionKey(chatId) : QByteArray();
        QString msgType = "ЛИЧНО";
        QString outgoingMessage = message;

        if (sessionKey.size() == KuznyechikWrapper::KEY_LENGTH) {
            QByteArray iv = KuznyechikWrapper::randomIv();
            QByteArray encrypted = KuznyechikWrapper::encrypt(message.toUtf8(), sessionKey, iv);
            outgoingMessage = QString::fromLatin1((iv + encrypted).toBase64());
            msgType = "ЛИЧНО_ENC";

            qDebug() << "КРИПТО: сообщение зашифровано, тип пакета:" << msgType;
        }

        QString packetText = QString("%1;%2;%3;%4;%5;%6\n")
                                 .arg(senderName, msgType, chatId, msgId, senderIdStr, outgoingMessage);
        QByteArray packetData = packetText.toUtf8();
        qDebug() << "СЫРОЙ ПАКЕТ В СЕТЬ:" << packetData;
        bool found = false;
        for (QTcpSocket *socket : authenticatedPeers) {
            if (socket && socket->property("peerId").toByteArray() == chatId.toUtf8()) {
                if (socket->state() == QAbstractSocket::ConnectedState) {
                    socket->write(packetData);
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            offlineBuffer[chatId].append(packetText);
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

        sendMyProfileToPeer(incomingSocket);
        sendMyPubKeyToPeer(incomingSocket);

        emit systemLogMessage(QString::fromUtf8("Система"),
                              QString::fromUtf8("Установлен новый надежный TCP-канал связи."));
    }
}

void ChatNetworkManager::onTcpReadyRead()
{
    QTcpSocket *senderSocket = qobject_cast<QTcpSocket*>(sender());
    if (!senderSocket) return;

    qDebug() << "ПРИЁМ: сработал onTcpReadyRead, доступно байт:" << senderSocket->bytesAvailable();

    while (senderSocket->canReadLine()) {
        QByteArray rawLine = senderSocket->readLine().trimmed();
        QString incomingText = QString::fromUtf8(rawLine);
        if (incomingText.isEmpty()) continue;

        QStringList parts = incomingText.split(";");
        if (parts.size() < 2) continue; // нужен как минимум sender;TYPE

        // Эти два поля одинаковы для всех типов пакетов
        QString senderName = parts[0].trimmed();
        QString chatType   = parts[1].trimmed(); // БЕСЕДА, ГРУППА, ЛИЧНО, PROFILE, REQ_PROFILE, HELLO

        if (chatType == "REQ_PROFILE") {
            sendMyProfileToPeer(senderSocket);
            continue;
        }

        if (chatType == "HELLO") {
            // Отправляется сразу после connectToHost() инициирующей стороной
            // (см. readRadarSignal), чтобы принимающая сторона тоже узнала,
            // кто это, и не пыталась открыть встречное соединение сама, а
            // заодно могла сразу выгрузить для него офлайн-буфер.
            if (parts.size() < 3) continue;
            QByteArray peerId = parts[2].trimmed().toUtf8();

            senderSocket->setProperty("peerId", peerId);
            senderSocket->setProperty("peerName", senderName);
            flushOfflineBufferTo(senderSocket, QString::fromUtf8(peerId));

            // === ДОБАВЛЯЕМ ОНЛАЙН-СТАТУС ===
            if (!onlinePeers.contains(peerId)) {
                PeerInfo info;
                info.name = senderName;
                info.ip = senderSocket->peerAddress();
                info.port = 0;
                info.lastSeen = QDateTime::currentDateTime();
                onlinePeers[peerId] = info;
                emit peerOnlineChanged(peerId, senderName, info.ip, true);
            } else {
                onlinePeers[peerId].lastSeen = QDateTime::currentDateTime();
                if (onlinePeers[peerId].name != senderName) {
                    onlinePeers[peerId].name = senderName;
                    emit peerOnlineChanged(peerId, senderName, onlinePeers[peerId].ip, true);
                }
            }

            continue;
        }

        if (chatType == "PROFILE") {
            // Раскладка пакета (см. sendMyProfileToPeer):
            // sender;PROFILE;aboutMe;avatarBase64;uid
            if (parts.size() < 5) continue;

            QString friendAboutMe = parts[2].trimmed();
            QString base64Data    = parts[3].trimmed();
            QString friendUID     = parts[4].trimmed();

            qDebug() << "СЕТЬ: получен профиль от" << senderName;

            QDir dir;
            if (!dir.exists("cache_profiles")) dir.mkdir("cache_profiles");

            QByteArray avatarBytes = QByteArray::fromBase64(base64Data.toUtf8());
            QFile friendAvatarFile("cache_profiles/" + friendUID + ".png");
            if (friendAvatarFile.open(QIODevice::WriteOnly)) {
                friendAvatarFile.write(avatarBytes);
                friendAvatarFile.close();
            }

            storageManager->saveFriendProfileData(friendUID, senderName, friendAboutMe);

            QString avatarCachePath = "cache_profiles/" + friendUID + ".png";
            emit profileReceived(friendUID, senderName, friendAboutMe);
            continue;
        }

        //криптографический ключ
        if (chatType == "PUBKEY") {
            if (parts.size() < 4) continue;
            QByteArray peerId = parts[2].trimmed().toUtf8();
            QByteArray theirPub = QByteArray::fromBase64(parts[3].trimmed().toUtf8());

            bool iAmInitiator = localUniqueId < peerId; // то же правило, что и для TCP-инициатора
            QByteArray sharedKey = KeyExchange::deriveSharedKey(myKxPriv, myKxPub, theirPub, iAmInitiator);
            if (!sharedKey.isEmpty() && storageManager) {
                storageManager->saveSessionKey(QString::fromUtf8(peerId), sharedKey);
                qDebug() << "КРИПТО: согласован ключ с" << senderName;
            }
            continue;
        }

        //обработка участников чата
        if (chatType == "GROUP_INVITE") {
            if (parts.size() < 4) continue;
            QString chatId = parts[2].trimmed();
            QStringList memberUids = parts[3].split(',', Qt::SkipEmptyParts);
            // Сохраняем группу в БД
            if (storageManager) {
                storageManager->saveGroupChatToFile(chatId, memberUids);
            }
            // Уведомляем UI о новом чате
            emit groupInviteReceived(chatId, memberUids);
            continue;
        }

        // Обработка группового ключа
        if (chatType == "GROUP_KEY") {
            // Формат: sender;GROUP_KEY;chatId;msgId;senderId;encryptedKeyBase64
            if (parts.size() < 6) continue;
            QString chatId = parts[2].trimmed();
            QByteArray msgId = parts[3].trimmed().toUtf8();
            QByteArray senderId = parts[4].trimmed().toUtf8();
            QString encryptedKeyBase64 = parts[5].trimmed();

            // Получаем попарный ключ с этим отправителем
            QByteArray peerKey = storageManager ? storageManager->getSessionKey(QString::fromUtf8(senderId)) : QByteArray();
            if (peerKey.isEmpty()) {
                qWarning() << "Нет попарного ключа для" << senderName << ", не могу расшифровать групповой ключ";
                continue;
            }

            QByteArray raw = QByteArray::fromBase64(encryptedKeyBase64.toUtf8());
            if (raw.size() < KuznyechikWrapper::IV_LENGTH) continue;
            QByteArray iv = raw.left(KuznyechikWrapper::IV_LENGTH);
            QByteArray ciphertext = raw.mid(KuznyechikWrapper::IV_LENGTH);
            QByteArray groupKey = KuznyechikWrapper::decrypt(ciphertext, peerKey, iv);

            if (!groupKey.isEmpty()) {
                groupKeys[chatId] = groupKey;
                if (storageManager) {
                    storageManager->saveGroupKey(chatId, groupKey);
                }
                qDebug() << "КРИПТО: получен групповой ключ для беседы" << chatId << "от" << senderName;
            } else {
                qWarning() << "Не удалось расшифровать групповой ключ от" << senderName;
            }
            continue;
        }

        // Обработка зашифрованного сообщения в беседе
        if (chatType == "GROUP_MSG_ENC") {
            if (parts.size() < 6) continue;
            QString chatId = parts[2].trimmed();
            QByteArray msgUniqueId = parts[3].trimmed().toUtf8();
            QByteArray msgSenderId = parts[4].trimmed().toUtf8();
            QString encryptedMsgBase64 = parts[5].trimmed();

            // Проверяем, есть ли ключ для этой беседы
            QByteArray groupKey = groupKeys.value(chatId);
            if (groupKey.isEmpty()) {
                // Попробуем загрузить из БД
                if (storageManager) {
                    groupKey = storageManager->loadGroupKey(chatId);
                    if (!groupKey.isEmpty()) {
                        groupKeys[chatId] = groupKey;
                    }
                }
            }

            if (groupKey.isEmpty()) {
                qWarning() << "Нет группового ключа для" << chatId << ", сообщение не расшифровано";
                // Можно сохранить в буфер для последующей обработки (но для простоты пропускаем)
                continue;
            }

            QByteArray raw = QByteArray::fromBase64(encryptedMsgBase64.toUtf8());
            if (raw.size() < KuznyechikWrapper::IV_LENGTH) continue;
            QByteArray iv = raw.left(KuznyechikWrapper::IV_LENGTH);
            QByteArray ciphertext = raw.mid(KuznyechikWrapper::IV_LENGTH);
            QString decryptedText = QString::fromUtf8(KuznyechikWrapper::decrypt(ciphertext, groupKey, iv));

            // Сохраняем информацию об отправителе
            senderSocket->setProperty("peerName", senderName);
            senderSocket->setProperty("peerId", msgSenderId);

            // Формируем сигнал для UI
            QString finalChatKey = chatId;
            QString logSender = senderName + QStringLiteral(" [Беседа]");
            emit messageReceived(finalChatKey, logSender, decryptedText, QString::fromUtf8(msgUniqueId));
            continue;
        }

        // Раскладка пакета сообщения: sender;TYPE;target;msgId;senderId;message
        // message — всегда "хвост" (parts.mid(5)), поэтому индексы 0..4 не съезжают,
        // даже если бы message содержал ';' (хотя UI это уже не даёт ввести).
        if (parts.size() < 6) continue;

        QString targetChat        = parts[2].trimmed();
        QByteArray msgUniqueId    = parts[3].trimmed().toUtf8();
        QByteArray msgSenderId    = parts[4].trimmed().toUtf8();
        QString messageText       = parts.mid(5).join(";");

        // Отфильтровываем свои же сообщения (например, если они вернутся эхом)
        if (msgSenderId == localUniqueId) continue;

        // Фильтр дублей — по уникальному ID сообщения, а не по ID отправителя,
        // иначе второе и все последующие сообщения от одного человека тихо
        // отбрасывались бы как "дубликат".
        if (processedMsgIds.contains(msgUniqueId)) continue;
        processedMsgIds.append(msgUniqueId);
        if (processedMsgIds.size() > 200) processedMsgIds.removeFirst();

        senderSocket->setProperty("peerName", senderName);
        senderSocket->setProperty("peerId", msgSenderId);

        QString finalChatKey;
        QString logSender;

        //  ЛОГИКА РАСПРЕДЕЛЕНИЯ КЛЮЧЕЙ И ОТПРАВКИ СИГНАЛА В UI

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
        // 3. Личное сообщение (ЛИЧНО или ЛИЧНО_ENC)
        else {
            if (chatType == "ЛИЧНО_ENC") {

                QByteArray sessionKey = storageManager ? storageManager->getSessionKey(QString::fromUtf8(msgSenderId)) : QByteArray();
                QByteArray raw = QByteArray::fromBase64(messageText.toUtf8());
                if (sessionKey.size() == KuznyechikWrapper::KEY_LENGTH && raw.size() > KuznyechikWrapper::IV_LENGTH) {
                    QByteArray iv = raw.left(KuznyechikWrapper::IV_LENGTH);
                    QByteArray ciphertext = raw.mid(KuznyechikWrapper::IV_LENGTH);
                    messageText = QString::fromUtf8(KuznyechikWrapper::decrypt(ciphertext, sessionKey, iv));

                    qDebug() << "КРИПТО: сообщение расшифровано:" << messageText;

                } else {
                    messageText = QString::fromUtf8("[не удалось расшифровать сообщение — нет ключа]");
                }
            }
            finalChatKey = QString::fromUtf8(msgSenderId);
            logSender = senderName + QStringLiteral(" [Лично]");
        }

        qDebug() << "ПРИЁМ: обработан пакет типа" << chatType << "от" << senderName << "текст:" << messageText;

        // Отправляем сигнал наружу, чтобы MainWindow вывел сообщение на экран!
        emit messageReceived(finalChatKey, logSender, messageText, QString::fromUtf8(msgUniqueId));
        qDebug() << "ПРИЁМ: сигнал messageReceived отправлен, ключ:" << finalChatKey;
        // ====================================================================
    }
}

void ChatNetworkManager::onTcpDisconnected()
{
    QTcpSocket *senderSocket = qobject_cast<QTcpSocket*>(sender());
    if (!senderSocket) return;

    QString peerName = senderSocket->property("peerName").toString();
    QByteArray peerId = senderSocket->property("peerId").toByteArray();

    // === УДАЛЯЕМ ИЗ ОНЛАЙН-СПИСКА ===
    if (!peerId.isEmpty() && onlinePeers.contains(peerId)) {
        QString name = onlinePeers[peerId].name;
        QHostAddress ip = onlinePeers[peerId].ip;
        onlinePeers.remove(peerId);
        emit peerOnlineChanged(peerId, name, ip, false);
    }

    if (peerName.isEmpty()) {
        peerName = QString::fromUtf8("Кто-то");
        qDebug() << "СЕТЬ: разрыв с" << peerName
                 << "код ошибки:" << senderSocket->error()
                 << senderSocket->errorString();
    }

    emit systemLogMessage(QString::fromUtf8("Система"),
                          peerName + QString::fromUtf8(" покинул сеть. Канал связи закрыт."));

    authenticatedPeers.removeAll(senderSocket);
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
                              .arg(TcpServer->serverPort())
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

            if (onlinePeers.contains(peerId)) {
                onlinePeers[peerId].lastSeen = QDateTime::currentDateTime();

                if (onlinePeers[peerId].name != peerName) {
                    onlinePeers[peerId].name = peerName;

                    // пользователь сменил ник, не переподключаясь
                    emit peerOnlineChanged(peerId, peerName, senderIp, true);
                }
            }
            else {
                // Новый пользователь в сети
                PeerInfo info;
                info.name = peerName;
                info.ip = senderIp;
                info.port = peerTcpPort;
                info.lastSeen = QDateTime::currentDateTime();
                onlinePeers[peerId] = info;

                emit peerOnlineChanged(peerId, peerName, senderIp, true);

                emit systemLogMessage(QString::fromUtf8("Система"),
                                      QString::fromUtf8("Пользователь %1 обнаружен в сети.").arg(peerName));
            }

            // Устанавливаем TCP-соединение с новым пиром, если его ещё нет
            bool alreadyConnected = false;
            for (QTcpSocket *socket : authenticatedPeers) {
                if (socket->property("peerId").toByteArray() == peerId) {
                    alreadyConnected = true;
                    break;
                }
            }

            bool weShouldInitiate = localUniqueId < peerId;

            if (!alreadyConnected && peerTcpPort > 0 && weShouldInitiate) {
                QTcpSocket *newClientSocket = new QTcpSocket(this);
                newClientSocket->setProperty("peerId", peerId);
                newClientSocket->setProperty("peerName", peerName);

                connect(newClientSocket, &QTcpSocket::readyRead, this, &ChatNetworkManager::onTcpReadyRead);
                connect(newClientSocket, &QTcpSocket::disconnected, this, &ChatNetworkManager::onTcpDisconnected);

                connect(newClientSocket, &QTcpSocket::connected, this, [this, newClientSocket, peerName, peerId]() {
                    QString helloPacket = QString("%1;HELLO;%2\n").arg(myNickname, QString::fromUtf8(localUniqueId));
                    newClientSocket->write(helloPacket.toUtf8());

                    sendMyProfileToPeer(newClientSocket);
                    sendMyPubKeyToPeer(newClientSocket);

                    // === ДОБАВЛЯЕМ ОНЛАЙН-СТАТУС ===
                    if (!onlinePeers.contains(peerId)) {
                        PeerInfo info;
                        info.name = peerName;
                        info.ip = newClientSocket->peerAddress();
                        info.port = 0;
                        info.lastSeen = QDateTime::currentDateTime();
                        onlinePeers[peerId] = info;
                        emit peerOnlineChanged(peerId, peerName, info.ip, true);
                    } else {
                        onlinePeers[peerId].lastSeen = QDateTime::currentDateTime();
                        if (onlinePeers[peerId].name != peerName) {
                            onlinePeers[peerId].name = peerName;
                            emit peerOnlineChanged(peerId, peerName, onlinePeers[peerId].ip, true);
                        }
                    }

                    qDebug() << "СЕТЬ: TCP-канал открыт с" << peerName << ", проверяем офлайн-буфер";
                    flushOfflineBufferTo(newClientSocket, QString::fromUtf8(peerId));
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

void ChatNetworkManager::flushOfflineBufferTo(QTcpSocket *socket, const QString &peerName)
{
    if (!offlineBuffer.contains(peerName) || offlineBuffer[peerName].isEmpty()) return;

    for (const QString &oldPacket : offlineBuffer[peerName]) {
        socket->write(oldPacket.toUtf8());
        socket->flush();
    }
    offlineBuffer[peerName].clear();
    qDebug() << "СЕТЬ: отложенные сообщения для" << peerName << "доставлены";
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

    QString localAboutMe = "Всем привет!";
    if (storageManager) {
        QString about = storageManager->getMyAboutMe();
        if (!about.isEmpty()) {
            localAboutMe = about;
        }
    }

    QFile avatarFile("my_avatar.png");
    QString base64Avatar = "";
    if (avatarFile.open(QIODevice::ReadOnly)) {
        base64Avatar = avatarFile.readAll().toBase64();
        avatarFile.close();
    }

    QString packetText = QString("%1;PROFILE;%2;%3;%4\n")
                             .arg(myNickname)
                             .arg(localAboutMe)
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

void ChatNetworkManager::requestProfileFromPeer(const QString &peerUid)
{
    for (QTcpSocket *socket : authenticatedPeers) {
        if (socket && socket->property("peerId").toByteArray() == peerUid.toUtf8()) {
            if (socket->state() == QAbstractSocket::ConnectedState) {
                QString packetText = QString("%1;REQ_PROFILE;;;\n").arg(myNickname);
                socket->write(packetText.toUtf8());
                break;
            }
        }
    }
}

void ChatNetworkManager::setStorageManager(ChatStorageManager *manager)
{
    storageManager = manager;
}

//метод отправки публичного ключа
void ChatNetworkManager::sendMyPubKeyToPeer(QTcpSocket *socket)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) return;
    QString packetText = QString("%1;PUBKEY;%2;%3\n")
                             .arg(myNickname, QString::fromUtf8(localUniqueId), QString::fromUtf8(myKxPub.toBase64()));
    socket->write(packetText.toUtf8());
}

// Генерация случайного 32-байтового ключа для группы
QByteArray ChatNetworkManager::generateGroupKey()
{
    QByteArray key(32, 0);
    for (int i = 0; i < 32; ++i) {
        key[i] = static_cast<char>(QRandomGenerator::global()->bounded(256));
    }
    return key;
}

// Отправить пакет конкретному участнику (если онлайн – в сокет, иначе в офлайн-буфер)
void ChatNetworkManager::sendPacketToPeer(const QString &peerUid, const QString &packetText)
{
    bool sent = false;
    for (QTcpSocket *socket : authenticatedPeers) {
        if (socket->property("peerId").toByteArray() == peerUid.toUtf8()) {
            if (socket->state() == QAbstractSocket::ConnectedState) {
                socket->write(packetText.toUtf8());
                sent = true;
                break;
            }
        }
    }
    if (!sent) {
        offlineBuffer[peerUid].append(packetText);
        qDebug() << "СЕТЬ: пакет для" << peerUid << "положен в офлайн-буфер";
    }
}

// Отправить групповой ключ конкретному участнику, зашифровав его попарным ключом
void ChatNetworkManager::sendGroupKeyToPeer(const QString &peerUid, const QString &chatId, const QByteArray &groupKey)
{
    // Получаем попарный ключ с этим участником
    QByteArray peerKey = storageManager ? storageManager->getSessionKey(peerUid) : QByteArray();
    if (peerKey.isEmpty()) {
        qWarning() << "Нет попарного ключа для" << peerUid << ", не могу отправить групповой ключ";
        return;
    }

    // Шифруем групповой ключ попарным ключом
    QByteArray iv = KuznyechikWrapper::randomIv();
    QByteArray encryptedKey = KuznyechikWrapper::encrypt(groupKey, peerKey, iv);
    QString encryptedKeyBase64 = QString::fromLatin1((iv + encryptedKey).toBase64());

    QString packetText = QString("%1;GROUP_KEY;%2;%3;%4;%5\n")
                             .arg(myNickname)
                             .arg(chatId)
                             .arg(QString::fromUtf8(localUniqueId) + "_key") // msgId не критичен
                             .arg(QString::fromUtf8(localUniqueId))
                             .arg(encryptedKeyBase64);

    sendPacketToPeer(peerUid, packetText);
    qDebug() << "СЕТЬ: групповой ключ для" << chatId << "отправлен" << peerUid;
}