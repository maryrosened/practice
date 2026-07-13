#ifndef INDICATORMANAGER_H
#define INDICATORMANAGER_H

#include <QObject>
#include <QMap>
#include <QListWidget>

// Отвечает за визуальные индикаторы поверх текста элементов списков:
// - зелёный/красный кружок статуса онлайн у контактов
// - значок + счётчик непрочитанных у чатов
// "Чистое" имя (без эмодзи/счётчика) всегда хранится в Qt::UserRole + 1 —
// это единственный источник правды для текста. Если имя контакта/чата
// меняется (пришёл новый профиль), обновляйте его через renameContact()/
// renameChat(), а не через item->setText() напрямую — иначе следующий
// вызов setContactOnline()/incrementChatUnread() затрёт ваше изменение старым
// закэшированным именем.
class IndicatorManager : public QObject
{
    Q_OBJECT
public:
    explicit IndicatorManager(QListWidget *contactsList, QListWidget *chatsList, QObject *parent = nullptr);

    void setContactOnline(const QString &uid, bool online);
    void renameContact(const QString &uid, const QString &newName);

    void incrementChatUnread(const QString &chatId); // +1 к счётчику непрочитанных
    void resetChatUnread(const QString &chatId);      // сбросить счётчик в 0
    void renameChat(const QString &chatId, const QString &newName);

private:
    QListWidget *m_contactsList;
    QListWidget *m_chatsList;
    QMap<QString, int> m_unreadCounts; // chatId -> количество непрочитанных

    QString cleanText(const QString &text) const; // убирает эмодзи из строки
    void renderChatItem(QListWidgetItem *item, const QString &chatId, const QString &name);
};

#endif // INDICATORMANAGER_H
