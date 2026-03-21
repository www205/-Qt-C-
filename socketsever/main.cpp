#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 修复 R3：原代码实例化 Server 并调用 show()，
    // 但 Server 继承 QTcpServer 没有 show() 方法，无法编译。
    // 改为显示 MainWindow，Server 由 MainWindow 内部管理。
    MainWindow w;
    w.show();

    return a.exec();
}
