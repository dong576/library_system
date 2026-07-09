#include "adminwindow.h"
#include "ui_adminwindow.h"
#include <QProcess>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTableWidgetItem>
#include <QDebug>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>

AdminWindow::AdminWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::AdminWindow)
{
    ui->setupUi(this);
    ui->tabWidget->setCurrentIndex(0);
    connect(ui->actionLogout, &QAction::triggered, this, &AdminWindow::onLogoutTriggered);

    // ---------- 1. 图书搜索表格 ----------
    ui->resultTable->setColumnCount(6);
    QStringList bookHeaders;
    bookHeaders << "ID" << "ISBN" << "书名" << "作者" << "总库存" << "可借库存";
    ui->resultTable->setHorizontalHeaderLabels(bookHeaders);
    ui->resultTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // ---------- 2. 借阅人查询表格 ----------
    ui->borrowerResultTable->setColumnCount(6);
    QStringList borrowerHeaders;
    borrowerHeaders << "用户名" << "姓名" << "借书日期" << "应还日期" << "归还日期" << "状态";
    ui->borrowerResultTable->setHorizontalHeaderLabels(borrowerHeaders);
    ui->borrowerResultTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // ---------- 3. 图书管理表格 ----------
    ui->manageBookTable->setColumnCount(6);
    ui->manageBookTable->setHorizontalHeaderLabels(bookHeaders);
    ui->manageBookTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // ---------- 4. 用户管理表格 ----------
    ui->userTable->setColumnCount(6);
    QStringList userHeaders;
    userHeaders << "ID" << "用户名" << "姓名" << "角色" << "状态" << "注册时间";
    ui->userTable->setHorizontalHeaderLabels(userHeaders);
    ui->userTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // ========== 连接信号槽 ==========
    // 图书查询
    connect(ui->searchButton, &QPushButton::clicked, this, &AdminWindow::onSearchButtonClicked);

    // 借阅人查询
    connect(ui->borrowerSearchButton, &QPushButton::clicked,
            this, &AdminWindow::onBorrowerSearchClicked);

    // 图书管理
    connect(ui->refreshBookListButton, &QPushButton::clicked,
            this, &AdminWindow::onRefreshBookListClicked);
    connect(ui->addBookButton, &QPushButton::clicked,
            this, &AdminWindow::onAddBookClicked);
    connect(ui->deleteBookButton, &QPushButton::clicked,
            this, &AdminWindow::onDeleteBookClicked);
    connect(ui->editStockButton, &QPushButton::clicked,
            this, &AdminWindow::onEditStockClicked);

    // 用户管理
    connect(ui->refreshUsersButton, &QPushButton::clicked,
            this, &AdminWindow::onRefreshUsersClicked);
    connect(ui->disableUserButton, &QPushButton::clicked,
            this, &AdminWindow::onDisableUserClicked);
    connect(ui->enableUserButton, &QPushButton::clicked,
            this, &AdminWindow::onEnableUserClicked);
    connect(ui->showOverdueButton, &QPushButton::clicked,
            this, &AdminWindow::onShowOverdueClicked);
}

AdminWindow::~AdminWindow()
{
    delete ui;
}

// ============================================================
//  1. 图书搜索（原有，保持不变）
// ============================================================
void AdminWindow::onSearchButtonClicked()
{
    QString keyword = ui->searchLineEdit->text().trimmed();
    if (keyword.isEmpty()) {
        return;
    }

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "search" << keyword;

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForStarted()) {
        qDebug() << "进程启动失败:" << process->errorString();
        process->deleteLater();
        return;
    }

    if (!process->waitForFinished(5000)) {
        qDebug() << "进程超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "无效 JSON:" << output;
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() != "success") {
        qDebug() << "搜索失败:" << obj["message"].toString();
        return;
    }

    QJsonArray data = obj["data"].toArray();
    ui->resultTable->setRowCount(data.size());

    for (int i = 0; i < data.size(); ++i) {
        QJsonObject book = data[i].toObject();
        ui->resultTable->setItem(i, 0, new QTableWidgetItem(QString::number(book["id"].toInt())));
        ui->resultTable->setItem(i, 1, new QTableWidgetItem(book["isbn"].toString()));
        ui->resultTable->setItem(i, 2, new QTableWidgetItem(book["title"].toString()));
        ui->resultTable->setItem(i, 3, new QTableWidgetItem(book["author"].toString()));
        ui->resultTable->setItem(i, 4, new QTableWidgetItem(QString::number(book["total_stock"].toInt())));
        ui->resultTable->setItem(i, 5, new QTableWidgetItem(QString::number(book["available_stock"].toInt())));
    }
}

// ============================================================
//  2. 借阅人查询（原有，保持不变）
// ============================================================
void AdminWindow::onBorrowerSearchClicked()
{
    QString title = ui->borrowerSearchLineEdit->text().trimmed();
    if (title.isEmpty()) return;

    bool showHistory = ui->showHistoryCheckBox->isChecked();
    QString historyFlag = showHistory ? "1" : "0";

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "borrowers" << title << historyFlag;

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "查询借阅人超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败:" << output;
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() != "success") {
        qDebug() << "查询失败:" << obj["message"].toString();
        return;
    }

    QJsonArray data = obj["data"].toArray();
    ui->borrowerResultTable->setRowCount(data.size());

    for (int i = 0; i < data.size(); ++i) {
        QJsonObject record = data[i].toObject();
        ui->borrowerResultTable->setItem(i, 0, new QTableWidgetItem(record["username"].toString()));
        ui->borrowerResultTable->setItem(i, 1, new QTableWidgetItem(record["real_name"].toString()));
        ui->borrowerResultTable->setItem(i, 2, new QTableWidgetItem(record["borrow_date"].toString()));
        ui->borrowerResultTable->setItem(i, 3, new QTableWidgetItem(record["due_date"].toString()));
        ui->borrowerResultTable->setItem(i, 4, new QTableWidgetItem(record["return_date"].toString()));
        ui->borrowerResultTable->setItem(i, 5, new QTableWidgetItem(record["status"].toString()));
    }
}

// ============================================================
//  3. 图书管理（新增）
// ============================================================
void AdminWindow::onRefreshBookListClicked()
{
    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "search" << "";  // 空关键词 = 查全部

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "刷新图书列表超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() != "success") {
        qDebug() << "刷新失败:" << obj["message"].toString();
        return;
    }

    QJsonArray data = obj["data"].toArray();
    ui->manageBookTable->setRowCount(data.size());

    for (int i = 0; i < data.size(); ++i) {
        QJsonObject book = data[i].toObject();
        ui->manageBookTable->setItem(i, 0, new QTableWidgetItem(QString::number(book["id"].toInt())));
        ui->manageBookTable->setItem(i, 1, new QTableWidgetItem(book["isbn"].toString()));
        ui->manageBookTable->setItem(i, 2, new QTableWidgetItem(book["title"].toString()));
        ui->manageBookTable->setItem(i, 3, new QTableWidgetItem(book["author"].toString()));
        ui->manageBookTable->setItem(i, 4, new QTableWidgetItem(QString::number(book["total_stock"].toInt())));
        ui->manageBookTable->setItem(i, 5, new QTableWidgetItem(QString::number(book["available_stock"].toInt())));
    }
}

void AdminWindow::onAddBookClicked()
{
    bool ok;
    QString isbn = QInputDialog::getText(this, "添加图书", "ISBN:", QLineEdit::Normal, "", &ok);
    if (!ok || isbn.isEmpty()) return;

    QString title = QInputDialog::getText(this, "添加图书", "书名:", QLineEdit::Normal, "", &ok);
    if (!ok || title.isEmpty()) return;

    QString author = QInputDialog::getText(this, "添加图书", "作者:", QLineEdit::Normal, "", &ok);
    if (!ok) return;

    int stock = QInputDialog::getInt(this, "添加图书", "总库存:", 1, 1, 9999, 1, &ok);
    if (!ok) return;

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "add_book" << isbn << title << author << QString::number(stock);

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "添加图书超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() == "success") {
        QMessageBox::information(this, "成功", obj["message"].toString());
        onRefreshBookListClicked();
    } else {
        QMessageBox::warning(this, "失败", obj["message"].toString());
    }
}

void AdminWindow::onDeleteBookClicked()
{
    int row = ui->manageBookTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先选择一本书");
        return;
    }

    int bookId = ui->manageBookTable->item(row, 0)->text().toInt();
    QString title = ui->manageBookTable->item(row, 2)->text();

    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(this, "确认删除", QString("确定要删除《%1》吗？").arg(title),
                                  QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) return;

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "delete_book" << QString::number(bookId);

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "删除图书超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() == "success") {
        QMessageBox::information(this, "成功", obj["message"].toString());
        onRefreshBookListClicked();
    } else {
        QMessageBox::warning(this, "失败", obj["message"].toString());
    }
}

void AdminWindow::onEditStockClicked()
{
    int row = ui->manageBookTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先选择一本书");
        return;
    }

    int bookId = ui->manageBookTable->item(row, 0)->text().toInt();
    int currentStock = ui->manageBookTable->item(row, 4)->text().toInt();

    bool ok;
    int newStock = QInputDialog::getInt(this, "修改库存",
                                        QString("当前总库存: %1\n输入新库存数量:").arg(currentStock),
                                        currentStock, 0, 9999, 1, &ok);
    if (!ok) return;

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "update_stock" << QString::number(bookId) << QString::number(newStock);

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "编辑库存超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() == "success") {
        QMessageBox::information(this, "成功", obj["message"].toString());
        onRefreshBookListClicked();
    } else {
        QMessageBox::warning(this, "失败", obj["message"].toString());
    }
}

// ============================================================
//  4. 用户管理（完整实现）
// ============================================================

void AdminWindow::onRefreshUsersClicked()
{
    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "get_all_users";

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "刷新用户列表超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() != "success") {
        QMessageBox::warning(this, "失败", obj["message"].toString());
        return;
    }

    QJsonArray data = obj["data"].toArray();
    ui->userTable->setRowCount(data.size());

    for (int i = 0; i < data.size(); ++i) {
        QJsonObject user = data[i].toObject();
        ui->userTable->setItem(i, 0, new QTableWidgetItem(QString::number(user["id"].toInt())));
        ui->userTable->setItem(i, 1, new QTableWidgetItem(user["username"].toString()));
        ui->userTable->setItem(i, 2, new QTableWidgetItem(user["real_name"].toString()));
        ui->userTable->setItem(i, 3, new QTableWidgetItem(user["role"].toString()));
        ui->userTable->setItem(i, 4, new QTableWidgetItem(user["status"].toString()));
        ui->userTable->setItem(i, 5, new QTableWidgetItem(user["created_at"].toString()));
    }
}

void AdminWindow::onDisableUserClicked()
{
    int row = ui->userTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先选择一个用户");
        return;
    }

    int userId = ui->userTable->item(row, 0)->text().toInt();
    QString username = ui->userTable->item(row, 1)->text();
    QString currentStatus = ui->userTable->item(row, 4)->text();

    if (currentStatus == "disabled") {
        QMessageBox::information(this, "提示", "该用户已被禁用");
        return;
    }

    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(this, "确认禁用",
                                  QString("确定要禁用用户 %1 吗？").arg(username),
                                  QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) return;

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "toggle_user" << QString::number(userId) << "disabled";

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "禁用用户超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() == "success") {
        QMessageBox::information(this, "成功", obj["message"].toString());
        onRefreshUsersClicked();  // 刷新列表
    } else {
        QMessageBox::warning(this, "失败", obj["message"].toString());
    }
}

void AdminWindow::onEnableUserClicked()
{
    int row = ui->userTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先选择一个用户");
        return;
    }

    int userId = ui->userTable->item(row, 0)->text().toInt();
    QString username = ui->userTable->item(row, 1)->text();
    QString currentStatus = ui->userTable->item(row, 4)->text();

    if (currentStatus == "active") {
        QMessageBox::information(this, "提示", "该用户已是启用状态");
        return;
    }

    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "toggle_user" << QString::number(userId) << "active";

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "启用用户超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() == "success") {
        QMessageBox::information(this, "成功", obj["message"].toString());
        onRefreshUsersClicked();  // 刷新列表
    } else {
        QMessageBox::warning(this, "失败", obj["message"].toString());
    }
}

void AdminWindow::onShowOverdueClicked()
{
    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    QStringList args;
    args << "-u" << scriptPath << "get_overdue_users";

    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->start(pythonExe, args);

    if (!process->waitForFinished(5000)) {
        qDebug() << "查询逾期用户超时";
        process->deleteLater();
        return;
    }

    QByteArray output = process->readAll();
    process->deleteLater();

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["status"].toString() != "success") {
        QMessageBox::warning(this, "失败", obj["message"].toString());
        return;
    }

    QJsonArray data = obj["data"].toArray();
    if (data.isEmpty()) {
        QMessageBox::information(this, "提示", "当前没有逾期未还书的用户");
        return;
    }

    QString msg = "📋 逾期用户列表：\n\n";
    for (int i = 0; i < data.size(); ++i) {
        QJsonObject u = data[i].toObject();
        msg += QString("【%1】%2（%3）\n   逾期 %4 本：%5\n\n")
               .arg(i + 1)
               .arg(u["real_name"].toString())
               .arg(u["username"].toString())
               .arg(u["overdue_count"].toInt())
               .arg(u["overdue_books"].toString());
    }
    QMessageBox::information(this, "逾期用户", msg);
}

void AdminWindow::onLogoutTriggered()
{
    emit logoutRequested();   // 发射退出信号
    this->close();            // 关闭当前窗口
}
