#include "login.h"
#include "client.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // S1：原 main.cpp 直接跳过登录进入聊天窗口。
    // 修复：先展示 Login 对话框收集凭据，被用户取消则直接退出。
    Login loginDialog;
    if (loginDialog.exec() != QDialog::Accepted)
        return 0;

    // 将凭据传入 Client，Client 内部做哈希后发送给服务端验证
    Client chatWindow(loginDialog.getUsername(), loginDialog.getPassword());
    chatWindow.show();

    return a.exec();
}
