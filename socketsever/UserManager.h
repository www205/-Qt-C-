#ifndef USERMANAGER_H
#define USERMANAGER_H

#include <QString>
#include <QSqlDatabase>

// S2/D2：UserManager 负责两件事：
//   1. 以 SQLite 存储用户账户（密码存 SHA-256 哈希，不存明文）
//   2. 持久化聊天记录（D1）
class UserManager {
public:
    static UserManager& getInstance();

    // S1/S3：在服务端验证凭据，参数为用户名 + 客户端已哈希的密码
    bool validateUser(const QString &username, const QString &passwordHash);

    // D1：将每条消息写入 messages 表；receiver 为空表示广播
    void saveMessage(const QString &sender, const QString &receiver, const QString &content);

    UserManager(UserManager const&)  = delete;
    void operator=(UserManager const&) = delete;

private:
    UserManager();
    void initDatabase(); // 建表
    void seedUsers();    // 首次运行时插入预置用户

    QSqlDatabase db;
};

#endif // USERMANAGER_H
