#pragma once
#ifndef CREATECHAT_H
#define CREATECHAT_H

#include <QDialog>
#include <QStringList>
#include <QMessageBox>

#include "protocolutils.h"

namespace Ui {
class CreateChat;
}

// Удобная структура, чтобы передавать и имя, и IP пользователя вместе
struct SelectedUser {
    QString name;
    QString uid;
};

class CreateChat : public QDialog
{
    Q_OBJECT

public:
    explicit CreateChat(QWidget *parent = nullptr);
    ~CreateChat();

    QString getChatName() const;

    // Возвращает список структур (Имя + IP) выбранных людей
    QList<SelectedUser> getSelectedContacts() const;

    // Заполняет список участников напрямую (без обращения к БД —
    // см. комментарий в .cpp, почему)
    void setContacts(const QList<SelectedUser> &contacts);

private slots:
    void on_createChat_pushButton_clicked();

    void on_cancel_pushButton_clicked();

private:
    Ui::CreateChat *ui;
};

#endif // CREATECHAT_H
