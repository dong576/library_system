// mainwindow.cpp
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "adminwindow.h"
#include "userwindow.h"
#include <QProcess>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QThread>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // 连接登录按钮点击信号
    connect(ui->loginButton, &QPushButton::clicked, this, &MainWindow::onLoginClicked);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onLoginClicked()
{
    QString username = ui->usernameEdit->text();
    QString password = ui->passwordEdit->text();

    // ========== 绝对路径配置（请务必确认这两行正确） ==========
    QString pythonExe = "D:/Code/ForWork/library_system/venv/bin/python.exe";
    QString scriptPath = "D:/Code/ForWork/library_system/backend/standalone.py";

    // ========== 构建参数 ==========
    QStringList args;
    args << "-u" << scriptPath << "login" << username << password;  // -u 禁用缓冲

    QProcess *process = new QProcess(this);
    // 合并输出通道，这样 stderr 也会进 stdout
    process->setProcessChannelMode(QProcess::MergedChannels);

    // 启动进程
    process->start(pythonExe, args);

    // 检查是否启动成功
    if (!process->waitForStarted()) {
        QString err = QString("进程启动失败: %1").arg(process->errorString());
        QMessageBox::critical(this, "错误", err);
        qDebug() << err;
        process->deleteLater();
        return;
    }

    // 等待完成（最多 5 秒，避免卡死）
    if (!process->waitForFinished(5000)) {
        QString err = QString("进程执行超时或失败: %1").arg(process->errorString());
        QMessageBox::critical(this, "错误", err);
        qDebug() << err;
        process->deleteLater();
        return;
    }

    // 读取所有输出（已合并）
    QByteArray output = process->readAll();
    int exitCode = process->exitCode();

    // ===== 详细调试输出 =====
    qDebug() << "========================================";
    qDebug() << "Python 路径:" << pythonExe;
    qDebug() << "脚本路径:" << scriptPath;
    qDebug() << "命令行参数:" << args;
    qDebug() << "退出码:" << exitCode;
    qDebug() << "输出字节数:" << output.size();
    qDebug() << "原始输出(QString):" << QString(output);
    qDebug() << "原始输出(Hex):" << output.toHex();
    qDebug() << "========================================";

    // 如果退出码非零，弹出错误
    if (exitCode != 0) {
        QString msg = QString("Python 进程异常退出 (代码 %1)\n\n输出内容:\n%2")
                          .arg(exitCode)
                          .arg(QString(output));
        QMessageBox::critical(this, "错误", msg);
        process->deleteLater();
        return;
    }

    // 尝试解析 JSON
    QJsonDocument doc = QJsonDocument::fromJson(output);
    if (doc.isNull()) {
        QString errorMsg = QString("后端返回的不是有效JSON。\n\n收到的原始内容:\n%1")
                               .arg(QString(output));
        QMessageBox::critical(this, "错误", errorMsg);
        process->deleteLater();
        return;
    }

    // 解析 JSON
    QJsonObject obj = doc.object();
    QString status = obj["status"].toString();
    if (status == "success") {
        QJsonObject data = obj["data"].toObject();
        QString role = data["role"].toString();
        QString realName = data["real_name"].toString();
        int userId = data["id"].toInt();

        // 根据角色创建不同的主窗口
        if (role == "admin") {
            AdminWindow *adminWin = new AdminWindow();
            adminWin->setAttribute(Qt::WA_DeleteOnClose);
            // 连接退出信号
            connect(adminWin, &AdminWindow::logoutRequested, this, &MainWindow::onLogout);
            adminWin->show();
        } else {
            UserWindow *userWin = new UserWindow();
            userWin->setAttribute(Qt::WA_DeleteOnClose);
            connect(userWin, &UserWindow::logoutRequested, this, &MainWindow::onLogout);
            userWin->setUserId(userId);   // 传递用户 ID
            userWin->show();
        }

        // 隐藏登录窗口（也可以 close()，看你想不想保留）
        this->hide();

        // 可选：把用户信息传给主窗口（后续会用到）
        // adminWin->setUserInfo(userId, realName); // 需要在 AdminWindow 中写 setUserInfo 方法
    } else {
        // 登录失败逻辑保持不变
        QString msg = obj["message"].toString();
        QMessageBox::warning(this, "登录失败", msg);
    }
    process->deleteLater();
}

void MainWindow::onLogout()
{
    this->show();   // 重新显示登录窗口
    // 注意：AdminWindow 或 UserWindow 已经被 close() 且因为 WA_DeleteOnClose 会自动删除
}
