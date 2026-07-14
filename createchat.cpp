#include "createchat.h"
#include "ui_createchat.h"

CreateChat::CreateChat(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::CreateChat)
{
    ui->setupUi(this);

    setWindowTitle("Создание беседы");

    // НАСТРОЙКА: Включаем режим множественного выбора кликом
    ui->party_listWidget->setSelectionMode(QAbstractItemView::MultiSelection);
}

// Заполняет список участников напрямую из уже загруженных контактов MainWindow —
// без обращения к БД. Раньше CreateChat создавал СВОЙ ChatStorageManager
// (а тот — свой QSqlDatabase-коннект), что подменяло дефолтное SQL-соединение
// всего приложения и после закрытия диалога оставляло его закрытым — из-за
// этого сообщения переставали сохраняться в БД до перезапуска приложения.
void CreateChat::setContacts(const QList<SelectedUser> &contacts)
{
    ui->party_listWidget->clear();
    for (const SelectedUser &user : contacts) {
        QListWidgetItem *item = new QListWidgetItem(user.name);
        item->setData(Qt::UserRole, user.uid);
        ui->party_listWidget->addItem(item);
    }
}

CreateChat::~CreateChat()
{
    delete ui;
}

// Возвращает текст из поля ввода (замените chatName_lineEdit на ваше имя виджета, если оно другое)
QString CreateChat::getChatName() const
{
    return ui->chatName_lineEdit->text().trimmed();
}

// получаем участников по uid
QList<SelectedUser> CreateChat::getSelectedContacts() const
{
    QList<SelectedUser> selectedUsers;
    QList<QListWidgetItem*> selectedItems = ui->party_listWidget->selectedItems();

    for (QListWidgetItem* item : selectedItems) {
        SelectedUser user;
        user.name = item->text();
        user.uid = item->data(Qt::UserRole).toString(); // теперь это UID
        selectedUsers.append(user);
    }

    return selectedUsers;
}

void CreateChat::on_createChat_pushButton_clicked()
{
    // Валидация полей перед закрытием окна
    if (getChatName().isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Пожалуйста, введите название чата.");
        return;
    }

    if (ProtocolUtils::containsForbiddenChars(getChatName())) {
        QMessageBox::warning(this, "Внимание", ProtocolUtils::forbiddenCharsWarning());
        return;
    }

    if (getSelectedContacts().isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Выберите хотя бы одного участника для беседы.");
        return;
    }

    accept(); // Закрываем окно с результатом "ОК"
}


void CreateChat::on_cancel_pushButton_clicked()
{
    reject(); // Закрываем окно с результатом "Отмена"
}

