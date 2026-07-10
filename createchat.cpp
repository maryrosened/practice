#include "createchat.h"
#include "ui_createchat.h"

CreateChat::CreateChat(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::CreateChat)
{
    ui->setupUi(this);

    // НАСТРОЙКА: Включаем режим множественного выбора кликом
    ui->party_listWidget->setSelectionMode(QAbstractItemView::MultiSelection);

    storageManager = new ChatStorageManager(this);

    // Подключаем сигнал: когда менеджер прочитает контакт с диска — UI добавит его на форму
    connect(storageManager, &ChatStorageManager::contactLoaded, this, [this](const QString &uid, const QString &name, const QString &ip) {
        Q_UNUSED(ip);
        QListWidgetItem *item = new QListWidgetItem(name);
        item->setData(Qt::UserRole, uid); // сохраняем UID
        ui->party_listWidget->addItem(item);
    });

    // ШАГ 1. Автоматическая загрузка сохраненных контактов из файла через менеджер
    storageManager->loadContacts();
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

