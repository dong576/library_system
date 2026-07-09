#include "userwindow.h"
#include "ui_userwindow.h"
#include <QProcess>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QMessageBox>
#include <QDebug>
#include <QHeaderView>

// 路径配置（可根据实际情况调整）
static const QString PYTHON_EXE = "D:/Code/ForWork/library_system/venv/bin/python.exe";
static const QString SCRIPT_PATH = "D:/Code/ForWork/library_system/backend/standalone.py";

UserWindow::UserWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::UserWindow)
{
    ui->setupUi(this);
    connect(ui->actionLogout, &QAction::triggered, this, &UserWindow::onLogoutTriggered);

    // 初始化图书表格
    ui->bookTable->setColumnCount(5);
    QStringList bookHeaders;
    bookHeaders << "ID" << "ISBN" << "书名" << "作者" << "可借库存";
    ui->bookTable->setHorizontalHeaderLabels(bookHeaders);
    ui->bookTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // 初始化我的借阅表格
    // 注意：这里设置列数，但 UI 文件可能覆盖，因此我们也在 loadMyBorrows 中强制设置
    ui->myBorrowTable->setColumnCount(5);
    QStringList borrowHeaders;
    borrowHeaders << "书名" << "借书日期" << "应还日期" << "状态" << "记录ID";
    ui->myBorrowTable->setHorizontalHeaderLabels(borrowHeaders);
    ui->myBorrowTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->myBorrowTable->setColumnHidden(4, true);  // 隐藏记录ID列

    // 连接信号槽
    connect(ui->searchButton, &QPushButton::clicked, this, &UserWindow::onSearchClicked);
    connect(ui->borrowButton, &QPushButton::clicked, this, &UserWindow::onBorrowClicked);
    connect(ui->returnButton, &QPushButton::clicked, this, &UserWindow::onReturnClicked);
}

UserWindow::~UserWindow()
{
    delete ui;
}

void UserWindow::setUserId(int id)
{
    m_userId = id;
    loadMyBorrows();  // 加载该用户的借阅记录
}

// ========== 辅助函数：调用 Python 脚本 ==========
QJsonObject UserWindow::callPython(const QStringList &args)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(PYTHON_EXE, args);

    if (!process.waitForFinished(5000)) {
        qDebug() << "Python 执行超时或失败:" << process.errorString();
        return QJsonObject();
    }

    QByteArray output = process.readAll();
    qDebug() << "Python output:" << output;

    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        qDebug() << "JSON 解析失败";
        return QJsonObject();
    }
    return doc.object();
}

// ========== 1. 搜索图书 ==========
void UserWindow::onSearchClicked()
{
    QString keyword = ui->searchEdit->text().trimmed();
    if (keyword.isEmpty()) {
        return;
    }

    QStringList args;
    args << "-u" << SCRIPT_PATH << "search" << keyword;

    QJsonObject obj = callPython(args);
    if (obj.isEmpty() || obj["status"].toString() != "success") {
        QMessageBox::warning(this, "搜索失败", obj["message"].toString());
        return;
    }

    QJsonArray data = obj["data"].toArray();
    ui->bookTable->setRowCount(data.size());

    for (int i = 0; i < data.size(); ++i) {
        QJsonObject book = data[i].toObject();
        ui->bookTable->setItem(i, 0, new QTableWidgetItem(QString::number(book["id"].toInt())));
        ui->bookTable->setItem(i, 1, new QTableWidgetItem(book["isbn"].toString()));
        ui->bookTable->setItem(i, 2, new QTableWidgetItem(book["title"].toString()));
        ui->bookTable->setItem(i, 3, new QTableWidgetItem(book["author"].toString()));
        ui->bookTable->setItem(i, 4, new QTableWidgetItem(QString::number(book["available_stock"].toInt())));
    }
}

// ========== 2. 借书 ==========
void UserWindow::onBorrowClicked()
{
    if (m_userId == -1) {
        QMessageBox::warning(this, "错误", "用户未登录");
        return;
    }

    int row = ui->bookTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先选择一本书");
        return;
    }

    int bookId = ui->bookTable->item(row, 0)->text().toInt();
    int available = ui->bookTable->item(row, 4)->text().toInt();
    if (available <= 0) {
        QMessageBox::warning(this, "提示", "该书库存不足，无法借阅");
        return;
    }

    QStringList args;
    args << "-u" << SCRIPT_PATH << "borrow" << QString::number(bookId) << QString::number(m_userId);

    QJsonObject obj = callPython(args);
    if (obj.isEmpty() || obj["status"].toString() != "success") {
        QMessageBox::warning(this, "借书失败", obj["message"].toString());
        return;
    }

    QMessageBox::information(this, "成功", obj["message"].toString());
    // 刷新：重新执行搜索
    onSearchClicked();
    loadMyBorrows();  // 更新我的借阅
}

// ========== 3. 还书 ==========
void UserWindow::onReturnClicked()
{
    if (m_userId == -1) {
        QMessageBox::warning(this, "错误", "用户未登录");
        return;
    }

    int row = ui->myBorrowTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先选择一条借阅记录");
        return;
    }

    // 获取状态列（第3列，索引从0开始）
    QString status = ui->myBorrowTable->item(row, 3)->text();
    if (status != "借出") {
        QMessageBox::warning(this, "提示", "该书已归还，无需再次还书");
        return;
    }

    // 获取隐藏的 record_id（第4列，索引4）
    QTableWidgetItem *idItem = ui->myBorrowTable->item(row, 4);
    if (!idItem) {
        QMessageBox::warning(this, "提示", "无法获取记录ID，请重新登录");
        return;
    }
    int recordId = idItem->text().toInt();

    QStringList args;
    args << "-u" << SCRIPT_PATH << "return" << QString::number(recordId);

    QJsonObject obj = callPython(args);
    if (obj.isEmpty() || obj["status"].toString() != "success") {
        QMessageBox::warning(this, "还书失败", obj["message"].toString());
        return;
    }

    QMessageBox::information(this, "成功", obj["message"].toString());
    loadMyBorrows();      // 刷新我的借阅
    onSearchClicked();    // 刷新图书列表（库存恢复）
}

// ========== 4. 加载我的借阅 ==========
void UserWindow::loadMyBorrows()
{
    if (m_userId == -1) {
        qDebug() << "用户未登录，无法加载借阅";
        return;
    }

    // 强制设置列数和隐藏列（防止 UI 文件覆盖）
    ui->myBorrowTable->setColumnCount(5);
    ui->myBorrowTable->setColumnHidden(4, true);

    QStringList args;
    args << "-u" << SCRIPT_PATH << "my_borrows" << QString::number(m_userId);

    QJsonObject obj = callPython(args);
    if (obj.isEmpty() || obj["status"].toString() != "success") {
        QMessageBox::warning(this, "加载借阅失败", obj["message"].toString());
        return;
    }

    QJsonArray data = obj["data"].toArray();
    ui->myBorrowTable->setRowCount(data.size());

    for (int i = 0; i < data.size(); ++i) {
        QJsonObject record = data[i].toObject();
        ui->myBorrowTable->setItem(i, 0, new QTableWidgetItem(record["title"].toString()));
        ui->myBorrowTable->setItem(i, 1, new QTableWidgetItem(record["borrow_date"].toString()));
        ui->myBorrowTable->setItem(i, 2, new QTableWidgetItem(record["due_date"].toString()));
        ui->myBorrowTable->setItem(i, 3, new QTableWidgetItem(record["status"].toString()));
        // 存储 record_id 用于还书（隐藏列）
        ui->myBorrowTable->setItem(i, 4, new QTableWidgetItem(QString::number(record["record_id"].toInt())));
        // 确保隐藏（每次设置后重新隐藏，以防被意外显示）
        ui->myBorrowTable->setColumnHidden(4, true);
    }
}

void UserWindow::onLogoutTriggered()
{
    emit logoutRequested();
    this->close();
}