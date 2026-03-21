#ifndef LOGIN_H
#define LOGIN_H

#include <QDialog>

namespace Ui {
class login;  // 与 ui_login.h 生成的类名保持一致（小写 l）
}

// S1：Login 对话框只负责收集凭据，不做任何本地验证。
// 验证逻辑已移至服务端（server.cpp::handleLogin）。
class Login : public QDialog
{
    Q_OBJECT
public:
    explicit Login(QWidget *parent = nullptr);
    ~Login();

    QString getUsername() const; // main.cpp 读取后传给 Client
    QString getPassword() const; // Client 会在发送前做 SHA-256 哈希

private slots:
    // UI 文件中按钮 objectName 是 pushButton，Qt 自动连接要求名称匹配
    void on_pushButton_clicked();

private:
    Ui::login *ui;  // 小写 login，与 ui_login.h 一致
};

#endif // LOGIN_H
