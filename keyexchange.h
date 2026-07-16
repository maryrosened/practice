#ifndef KEYEXCHANGE_H
#define KEYEXCHANGE_H

#include <QByteArray>
#include <sodium.h>

class KeyExchange
{
public:
    static void generateKeyPair(QByteArray &publicKey, QByteArray &privateKey)
    {
        publicKey.resize(crypto_kx_PUBLICKEYBYTES);
        privateKey.resize(crypto_kx_SECRETKEYBYTES);
        crypto_kx_keypair(reinterpret_cast<unsigned char*>(publicKey.data()),
                          reinterpret_cast<unsigned char*>(privateKey.data()));
    }

    // isInitiator — тот, у кого UID меньше (как в вашем правиле для TCP-инициатора)
    static QByteArray deriveSharedKey(const QByteArray &myPriv, const QByteArray &myPub,
                                      const QByteArray &theirPub, bool isInitiator)
    {
        if (theirPub.size() != crypto_kx_PUBLICKEYBYTES) return QByteArray();

        unsigned char rx[crypto_kx_SESSIONKEYBYTES], tx[crypto_kx_SESSIONKEYBYTES];
        int result;
        if (isInitiator) {
            result = crypto_kx_client_session_keys(rx, tx,
                                                   (const unsigned char*)myPub.constData(), (const unsigned char*)myPriv.constData(),
                                                   (const unsigned char*)theirPub.constData());
            if (result != 0) return QByteArray();
            return QByteArray(reinterpret_cast<char*>(tx), crypto_kx_SESSIONKEYBYTES); // <-- было и осталось tx
        } else {
            result = crypto_kx_server_session_keys(rx, tx,
                                                   (const unsigned char*)myPub.constData(), (const unsigned char*)myPriv.constData(),
                                                   (const unsigned char*)theirPub.constData());
            if (result != 0) return QByteArray();
            return QByteArray(reinterpret_cast<char*>(rx), crypto_kx_SESSIONKEYBYTES); // <-- было tx, стало rx
        }
    }
};

#endif // KEYEXCHANGE_H
