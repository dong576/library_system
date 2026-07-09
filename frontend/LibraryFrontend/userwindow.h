#ifndef USERWINDOW_H
#define USERWINDOW_H

#include <QMainWindow>
#include <QTableWidgetItem>

QT_BEGIN_NAMESPACE
namespace Ui { class UserWindow; }
QT_END_NAMESPACE

class UserWindow : public QMainWindow
{
    Q_OBJECT

public:
    UserWindow(QWidget *parent = nullptr);
    ~UserWindow();

    // 设置当前用户 ID，并自动加载借阅记录
    void setUserId(int id);

private slots:
    void onSearchClicked();
    void onBorrowClicked();
    void onReturnClicked();
    void loadMyBorrows();

    void onLogoutTriggered();   // 新增
private:
    Ui::UserWindow *ui;
    int m_userId = -1;  // 当前登录用户 ID

    // 辅助函数：调用 Python 脚本并返回 JSON 对象
    QJsonObject callPython(const QStringList &args);
signals:
    void logoutRequested();   // 退出登录信号
};

#endif // USERWINDOW_H