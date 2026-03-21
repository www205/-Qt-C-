#include "login.h"
#include "ui_login.h"
#include <QMessageBox>

Login::Login(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::login)  // 小写 login，与 ui_login.h 生成的类名一致
{
    ui->setupUi(this);
}

Login::~Login()
{
    delete ui;
}

void Login::on_pushButton_clicked()  // 与 UI 中 pushButton 的 objectName 对应
{
    // S1：原代码在客户端硬编码 "user"/"password" 做验证，
    // 修复：客户端只校验字段非空，真正的身份验证由服务端完成。
    if (ui->username->text().trimmed().isEmpty()
        || ui->password->text().isEmpty()) {
        QMessageBox::warning(this, "提示", "用户名和密码不能为空。");
        return;
    }
    accept(); // 关闭对话框，main.cpp 通过 getter 读取凭据
}

QString Login::getUsername() const
{
    return ui->username->text().trimmed();
}

QString Login::getPassword() const
{
    return ui->password->text(); // 明文仅在此函数返回值中短暂存在
}
