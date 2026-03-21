#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "server.h"
#include <QHostAddress>  // QHostAddress::Any，不依赖传递包含
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , server(new Server(this)) // Server 的父对象是 MainWindow，随窗口销毁自动释放
{
    ui->setupUi(this);

    // 修复 R4：原代码从未调用 listen()，服务器不会监听任何端口。
    // 在这里启动监听，端口 5555 与客户端 connectToHost 保持一致。
    if (!server->listen(QHostAddress::Any, 5555)) {
        QMessageBox::critical(this, "启动失败",
                              "服务器无法监听端口 5555，请检查端口是否被占用。");
    } else {
        // 标题栏直接显示 TLS 是否生效，方便调试
        const QString sslStatus = server->isSslReady() ? "🔒 TLS 已启用" : "⚠️ TLS 未启用（缺少证书）";
        setWindowTitle(QString("聊天室服务器 - 监听中 :5555  |  %1").arg(sslStatus));
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}
