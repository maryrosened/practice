#ifndef CHATNETWORKMANAGER_H
#define CHATNETWORKMANAGER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QTimer>
#include <QHostAddress>
#include <QDateTime>
#include <QMap>
#include <QList>
#include <QSet>
#include <QNetworkInterface>
#include <QNetworkAddressEntry>
#include <QFile>
#include <QTextStream>
#include <QDir>

#include "chatstoragemanager.h"

class ChatNetworkManager : public QObject
{
    Q_OBJECT
public:
    explicit ChatNetworkManager(QObject *parent = nullptr);
    ~ChatNetworkManager();

    // Методы управления сетью из главного окна.
    // startNetwork() — единственное место, где реально создаются сокеты/таймеры
    // и открывается порт. Конструктор этого не делает (см. .cpp).
    void startNetwork(const QString &nickname, const QByteArray &uid);
    void updateNickname(const QString &newNickname);
    void sendMessage(const QString &chatId, const QString &message, bool isGroup, const QStringList &memberUids);
    void sendMyProfileToPeer(QTcpSocket *socket);
    void broadcastMyProfile();
    void requestProfileFromPeer(const QString &peerName);
    void setStorageManager(ChatStorageManager *manager);

signals:
    // Сигналы для связи с UI (MainWindow будет их ловить)
    void systemLogMessage(const QString &sender, const QString &message);
    void messageReceived(const QString &chatKey, const QString &sender, const QString &message, const QString &msgId);
    void peerOnlineChanged(const QByteArray &id, const QString &name, const QHostAddress &ip, bool isOnline);
    void profileReceived(const QString &uid, const QString &name, const QString &aboutMe);
private slots:
    // Внутренние сетевые слоты менеджера
    void onNewTcpConnection();
    void onTcpReadyRead();
    void onTcpDisconnected();
    void sendRadarSignal();
    void readRadarSignal();
    void slotCleanupOfflineUsers();

private:
    void updateNetworkAddresses();
    void flushOfflineBufferTo(QTcpSocket *socket, const QString &peerName);

private:

    ChatStorageManager *storageManager = nullptr;

    // Сетевые объекты
    QTcpServer *TcpServer = nullptr;
    QUdpSocket *udpRadarSocket = nullptr;
    QTimer *broadcastTimer = nullptr;
    QTimer *cleanupTimer = nullptr;

    // Списки и буферы
    QList<QTcpSocket*> authenticatedPeers;
    QList<QHostAddress> realBroadcastAddresses;

    // ВАЖНО (известное ограничение): буфер офлайн-сообщений ключуется по НИКУ,
    // а не по UID пользователя. Если адресат сменит ник, пока не в сети,
    // отложенные сообщения для него "потеряются". Полноценное решение — завести
    // сквозной UID-ключ и в chats.txt/contacts.txt, а не только в сети; это
    // отдельный рефакторинг схемы хранения, выходящий за рамки текущей правки.
    QMap<QString, QStringList> offlineBuffer;

    // Список ID уже обработанных сообщений (реальный messageUniqueId из пакета,
    // не UID отправителя) — защита от повторной обработки одного и того же
    // сообщения, если оно почему-то придёт дважды.
    QList<QByteArray> processedMsgIds;

    // Данные нашего пользователя (нужны для формирования пакетов)
    QString myNickname;
    QByteArray localUniqueId;

    // Константы конфигурации сети
    static const qint32 broadcastInterval = 4000;
    static const unsigned broadcastPort = 52670;
    static const unsigned fixedTcpPort = 52670;

    // Структура мониторинга онлайна
    struct PeerInfo {
        QString name;
        QHostAddress ip;
        quint16 port;
        QDateTime lastSeen;
    };
    QMap<QByteArray, PeerInfo> onlinePeers;
};

#endif // CHATNETWORKMANAGER_H
