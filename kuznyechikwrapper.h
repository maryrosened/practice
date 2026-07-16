#ifndef KUZNYECHIKWRAPPER_H
#define KUZNYECHIKWRAPPER_H

#include <QByteArray>
#include "encryptor/Kuznyechik.hpp"
#include <QRandomGenerator>

class KuznyechikWrapper
{
public:
    static const int KEY_LENGTH = 32; // 256 бит
    static const int IV_LENGTH = 16;  // размер блока

    // key и iv — сырые байты нужной длины (проверяйте размер до вызова!)
    static QByteArray encrypt(const QByteArray &plaintext, const QByteArray &key, const QByteArray &iv)
    {
        ByteBlock keyBlock(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(key.constData())), key.size());
        ByteBlock ivBlock(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(iv.constData())), iv.size());
        ByteBlock msgBlock(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(plaintext.constData())), plaintext.size());
        ByteBlock result;
        CFB_Mode<Kuznyechik> cipher(Kuznyechik(keyBlock), ivBlock);
        cipher.encrypt(msgBlock, result);
        return QByteArray(reinterpret_cast<const char*>(result.byte_ptr()), result.size());
    }

    static QByteArray decrypt(const QByteArray &ciphertext, const QByteArray &key, const QByteArray &iv)
    {
        ByteBlock keyBlock(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(key.constData())), key.size());
        ByteBlock ivBlock(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(iv.constData())), iv.size());
        ByteBlock ctBlock(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(ciphertext.constData())), ciphertext.size());
        ByteBlock result;
        CFB_Mode<Kuznyechik> cipher(Kuznyechik(keyBlock), ivBlock);
        cipher.decrypt(ctBlock, result);
        return QByteArray(reinterpret_cast<const char*>(result.byte_ptr()), result.size());
    }

    static QByteArray randomIv()
    {
        QByteArray iv(IV_LENGTH, 0);
        for (int i = 0; i < IV_LENGTH; ++i)
            iv[i] = static_cast<char>(QRandomGenerator::global()->bounded(256));
        return iv;
    }
};

#endif // KUZNYECHIKWRAPPER_H
