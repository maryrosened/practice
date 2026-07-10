#ifndef INDICATORMANAGER_H
#define INDICATORMANAGER_H

#include <QWidget>
#include <QObject>
// #include <QIcon>
#include <QSet>
#include <QListWidget>

class IndicatorManager : public QObject
{
    Q_OBJECT
public:
    explicit IndicatorManager(QListWidget *contactsList, QListWidget *chatsList, QObject *parent = nullptr);

    void setContactOnline(const QString &uid, bool online);
    void setChatUnread(const QString &chatId, bool unread);
    void resetChatUnread(const QString &chatId); // алиас для setChatUnread(..., false)

private:
    QListWidget *m_contactsList;
    QListWidget *m_chatsList;
    // QIcon m_onlineIcon;
    // QIcon m_offlineIcon;   // опционально
    // QIcon m_unreadIcon;
    QSet<QString> m_unreadChats; // хранит состояние непрочитанных
    QString cleanText(const QString &text) const; // убирает эмодзи из строки

    void loadIcons();
};

#endif // INDICATORMANAGER_H
