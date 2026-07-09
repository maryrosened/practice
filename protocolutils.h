#ifndef PROTOCOLUTILS_H
#define PROTOCOLUTILS_H

#include <QString>

// Наш сетевой протокол текстовый, поля разделены символом ';', а сами пакеты —
// символом перевода строки (см. QTcpSocket::canReadLine() в ChatNetworkManager).
// Поэтому пользовательский текст (ник, "о себе", название беседы, сообщение)
// не должен содержать эти служебные символы — иначе поля пакета "разъедутся".
//
// Также запрещаем ':', так как он используется как разделитель внутри поля
// "название_беседы:участник1,участник2" (см. ChatNetworkManager::sendMessage).
namespace ProtocolUtils {

inline bool containsForbiddenChars(const QString &text)
{
    return text.contains(';') || text.contains(':') ||
           text.contains('\n') || text.contains('\r');
}

// Единое сообщение для QMessageBox::warning, чтобы текст был одинаковым везде.
inline QString forbiddenCharsWarning()
{
    return QString::fromUtf8(
        "Нельзя использовать символы ';', ':' и переносы строк — "
        "они используются внутри сетевого протокола чата.");
}

} // namespace ProtocolUtils

#endif // PROTOCOLUTILS_H
