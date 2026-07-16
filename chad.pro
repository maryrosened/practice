QT += widgets network

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    chatnetworkmanager.cpp \
    chatstoragemanager.cpp \
    createchat.cpp \
    databasemanager.cpp \
    encryptor/Kuznyechik.cpp \
    encryptor/mycrypto.cpp \
    friendprofile.cpp \
    indicatormanager.cpp \
    main.cpp \
    mainwindow.cpp \
    profiledialog.cpp

HEADERS += \
    chatnetworkmanager.h \
    chatstoragemanager.h \
    createchat.h \
    databasemanager.h \
    encryptor/Kuznyechik.hpp \
    encryptor/modes.hpp \
    encryptor/mycrypto.hpp \
    friendprofile.h \
    indicatormanager.h \
    keyexchange.h \
    kuznyechikwrapper.h \
    mainwindow.h \
    profiledialog.h \
    protocolutils.h

FORMS += \
    createchat.ui \
    friendprofile.ui \
    mainwindow.ui \
    profiledialog.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

QT += sql

RESOURCES += \
    style.qrc

DISTFILES += \
    encryptor/test.txt

INCLUDEPATH += $$PWD/libsodium
LIBS += -L$$PWD/libsodium -lsodium