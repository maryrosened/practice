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
    ~ChatNetworkManager(); // Это деструктор, он сработает при уничтожении менеджера

    // Методы управления сетью из главного окна
    void startNetwork(const QString &nickname, const QByteArray &uid);
    void updateNickname(const QString &newNickname);
    void sendMessage(const QString &chatName, const QString &message, bool isGroup, const QStringList &members);    void sendMyProfileToPeer(QTcpSocket *socket);
    void broadcastMyProfile();
    void requestProfileFromPeer(const QString &peerName);

signals:
    // Сигналы для связи с UI (MainWindow будет их ловить)
    void systemLogMessage(const QString &sender, const QString &message);
    void messageReceived(const QString &chatKey, const QString &sender, const QString &message);
    void peerOnlineChanged(const QByteArray &id, const QString &name, const QHostAddress &ip, bool isOnline);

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

private:

    ChatStorageManager *storageManager;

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
