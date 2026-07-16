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
#include "keyexchange.h"
#include "kuznyechikwrapper.h"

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
    void sendMyPubKeyToPeer(QTcpSocket *socket);
    void sendRawPacket(const QString &peerUid, const QString &packetText) {
        sendPacketToPeer(peerUid, packetText);
    }

signals:
    // Сигналы для связи с UI (MainWindow будет их ловить)
    void systemLogMessage(const QString &sender, const QString &message);
    void messageReceived(const QString &chatKey, const QString &sender, const QString &message, const QString &msgId);
    void peerOnlineChanged(const QByteArray &id, const QString &name, const QHostAddress &ip, bool isOnline);
    void profileReceived(const QString &uid, const QString &name, const QString &aboutMe);
    void groupInviteReceived(const QString &chatId, const QStringList &members);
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
    //ключи для групповых чатов
    void sendGroupKeyToPeer(const QString &peerUid, const QString &chatId, const QByteArray &groupKey);
    void sendPacketToPeer(const QString &peerUid, const QString &packetText);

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

    QMap<QString, QStringList> offlineBuffer;

    QList<QByteArray> processedMsgIds;

    // Данные пользователя (нужны для формирования пакетов)
    QString myNickname;
    QByteArray localUniqueId;

    //генерация ключей (для 2)
    QByteArray myKxPub;
    QByteArray myKxPriv;

    //генерация ключей 3+
    QHash<QString, QByteArray> groupKeys;
    QByteArray generateGroupKey(); // случайный 32-байтовый ключ

    // Константы конфигурации сети
    static const qint32 broadcastInterval = 2000;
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
