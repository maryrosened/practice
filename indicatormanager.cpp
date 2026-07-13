#include "indicatormanager.h"
#include <QRegExp>

IndicatorManager::IndicatorManager(QListWidget *contactsList, QListWidget *chatsList, QObject *parent)
    : QObject(parent)
    , m_contactsList(contactsList)
    , m_chatsList(chatsList)
{
}

// Удаляет эмодзи/счётчик, которые сама же IndicatorManager дописывает к тексту
QString IndicatorManager::cleanText(const QString &text) const
{
    QString clean = text;
    clean.remove(QRegExp("[🟢🔴]"));
    clean.remove(QRegExp("📨\\s*\\d*"));
    return clean.trimmed();
}

void IndicatorManager::setContactOnline(const QString &uid, bool online)
{
    if (!m_contactsList) return;
    for (int i = 0; i < m_contactsList->count(); ++i) {
        QListWidgetItem *item = m_contactsList->item(i);
        if (item->data(Qt::UserRole).toString() == uid) {
            QString name = item->data(Qt::UserRole + 1).toString();
            if (name.isEmpty()) name = cleanText(item->text());

            item->setText(name + (online ? " 🟢" : " 🔴"));
            item->setData(Qt::UserRole + 1, name);
            break;
        }
    }
}

void IndicatorManager::renameContact(const QString &uid, const QString &newName)
{
    if (!m_contactsList) return;
    for (int i = 0; i < m_contactsList->count(); ++i) {
        QListWidgetItem *item = m_contactsList->item(i);
        if (item->data(Qt::UserRole).toString() == uid) {
            // Сохраняем текущий статус (🟢/🔴), просто меняем имя перед ним
            bool wasOnline = item->text().contains("🟢");
            item->setData(Qt::UserRole + 1, newName);
            item->setText(newName + (wasOnline ? " 🟢" : " 🔴"));
            break;
        }
    }
}

void IndicatorManager::renderChatItem(QListWidgetItem *item, const QString &chatId, const QString &name)
{
    int unread = m_unreadCounts.value(chatId, 0);
    if (unread > 0) {
        item->setText(QString("%1 📨 +%2").arg(name).arg(unread));
    } else {
        item->setText(name);
    }
    item->setData(Qt::UserRole + 1, name);
}

void IndicatorManager::incrementChatUnread(const QString &chatId)
{
    if (!m_chatsList) return;
    m_unreadCounts[chatId] = m_unreadCounts.value(chatId, 0) + 1;

    for (int i = 0; i < m_chatsList->count(); ++i) {
        QListWidgetItem *item = m_chatsList->item(i);
        if (item->data(Qt::UserRole).toString() == chatId) {
            QString name = item->data(Qt::UserRole + 1).toString();
            if (name.isEmpty()) name = cleanText(item->text());
            renderChatItem(item, chatId, name);
            break;
        }
    }
}

void IndicatorManager::resetChatUnread(const QString &chatId)
{
    m_unreadCounts.remove(chatId);
    if (!m_chatsList) return;

    for (int i = 0; i < m_chatsList->count(); ++i) {
        QListWidgetItem *item = m_chatsList->item(i);
        if (item->data(Qt::UserRole).toString() == chatId) {
            QString name = item->data(Qt::UserRole + 1).toString();
            if (name.isEmpty()) name = cleanText(item->text());
            renderChatItem(item, chatId, name);
            break;
        }
    }
}

void IndicatorManager::renameChat(const QString &chatId, const QString &newName)
{
    if (!m_chatsList) return;
    for (int i = 0; i < m_chatsList->count(); ++i) {
        QListWidgetItem *item = m_chatsList->item(i);
        if (item->data(Qt::UserRole).toString() == chatId) {
            renderChatItem(item, chatId, newName); // сразу отрисует с актуальным именем и счётчиком
            break;
        }
    }
}
