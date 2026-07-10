#include "indicatormanager.h"

IndicatorManager::IndicatorManager(QListWidget *contactsList, QListWidget *chatsList, QObject *parent)
    : QObject(parent)
    , m_contactsList(contactsList)
    , m_chatsList(chatsList)
{
}

// void IndicatorManager::loadIcons()
// {
//     // Загрузка из ресурсов
//     m_onlineIcon = QIcon(":/led/green.png");
//     m_offlineIcon = QIcon(":/led/red.png"); // если есть
//     m_unreadIcon = QIcon(":/led/green.png");
// }

// Удаляет эмодзи-символы из текста (если они есть)
QString IndicatorManager::cleanText(const QString &text) const
{
    QString clean = text;
    clean.remove("🟢");
    clean.remove("🔴");
    clean.remove("📨");
    // можно добавить другие символы, если используете
    return clean.trimmed();
}

void IndicatorManager::setContactOnline(const QString &uid, bool online)
{
    if (!m_contactsList) return;
    for (int i = 0; i < m_contactsList->count(); ++i) {
        QListWidgetItem *item = m_contactsList->item(i);
        if (item->data(Qt::UserRole).toString() == uid) {
            // Берём чистое имя из UserRole+1
            QString name = item->data(Qt::UserRole + 1).toString();
            if (name.isEmpty()) {
                name = cleanText(item->text());
            }
            if (online) {
                item->setText(name + " 🟢");
            } else {
                item->setText(name + " 🔴");  // <-- вместо удаления иконки ставим красный
            }
            // Обновляем сохранённое чистое имя
            item->setData(Qt::UserRole + 1, name);
            break;
        }
    }
}

void IndicatorManager::setChatUnread(const QString &chatId, bool unread)
{
    if (!m_chatsList) return;
    for (int i = 0; i < m_chatsList->count(); ++i) {
        QListWidgetItem *item = m_chatsList->item(i);
        if (item->data(Qt::UserRole).toString() == chatId) {
            QString name = item->data(Qt::UserRole + 1).toString();
            if (name.isEmpty()) {
                name = cleanText(item->text());
            }
            if (unread) {
                item->setText(name + " 📨");
                m_unreadChats.insert(chatId);
            } else {
                item->setText(name);
                m_unreadChats.remove(chatId);
            }
            item->setData(Qt::UserRole + 1, name);
            break;
        }
    }
}

void IndicatorManager::resetChatUnread(const QString &chatId)
{
    setChatUnread(chatId, false);
}