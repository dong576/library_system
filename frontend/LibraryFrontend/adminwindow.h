#ifndef ADMINWINDOW_H
#define ADMINWINDOW_H
#include <QMainWindow>
#include <QTableWidgetItem>
namespace Ui {
class AdminWindow;
}

class AdminWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit AdminWindow(QWidget *parent = nullptr);
    ~AdminWindow();
private slots:
    // 图书查询
    void onSearchButtonClicked();

    // 借阅人查询
    void onBorrowerSearchClicked();

    // 图书管理
    void onRefreshBookListClicked();
    void onAddBookClicked();
    void onDeleteBookClicked();
    void onEditStockClicked();

    // 用户管理（这些可以先留空，后续实现）
    void onRefreshUsersClicked();
    void onDisableUserClicked();
    void onEnableUserClicked();
    void onShowOverdueClicked();

    void onLogoutTriggered();
private:
    Ui::AdminWindow *ui;
signals:
    void logoutRequested();   // 退出登录信号
};

#endif // ADMINWINDOW_H
