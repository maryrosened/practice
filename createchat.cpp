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
    connect(storageManager, &ChatStorageManager::contactLoaded, this, [this](const QString &name, const QString &ip) {
        QListWidgetItem *item = new QListWidgetItem(name);
        item->setData(Qt::UserRole, ip); // Сохраняем IP скрытно внутри элемента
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

// Собираем имена и IP всех, по кому кликнули
QList<SelectedUser> CreateChat::getSelectedContacts() const
{
    QList<SelectedUser> selectedUsers;

    // Берем только те элементы, которые сейчас подсвечены
    QList<QListWidgetItem*> selectedItems = ui->party_listWidget->selectedItems();

    for (QListWidgetItem* item : selectedItems) {
        SelectedUser user;
        user.name = item->text();                      // Имя пользователя из текста строки
        user.ip = item->data(Qt::UserRole).toString(); // IP-адрес, который мы сохраняли через setData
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

