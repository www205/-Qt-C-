#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

// 修复 R3：Server 继承 QTcpServer（非 QWidget），不能直接 show()。
// 正确做法是让 MainWindow 持有 Server，由 MainWindow 作为可视窗口。
class Server;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui;
    Server *server; // MainWindow 负责 Server 的生命周期管理
};
#endif // MAINWINDOW_H
