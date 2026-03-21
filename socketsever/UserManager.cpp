#include "UserManager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QDebug>

// S2：SHA-256 哈希辅助函数，服务端也用它预处理预置密码
static QString hashPassword(const QString &password)
{
    return QCryptographicHash::hash(password.toUtf8(),
                                   QCryptographicHash::Sha256).toHex();
}

UserManager& UserManager::getInstance()
{
    static UserManager instance;
    return instance;
}

UserManager::UserManager()
{
    initDatabase();
}

void UserManager::initDatabase()
{
    // D2：使用 SQLite，数据库文件落盘，重启后数据不丢失
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName("chatroom.db");

    if (!db.open()) {
        qCritical() << "无法打开数据库:" << db.lastError().text();
        return;
    }

    QSqlQuery q(db);

    // D2：用户表——password_hash 只存哈希，杜绝明文泄露
    q.exec("CREATE TABLE IF NOT EXISTS users ("
           "  id            INTEGER PRIMARY KEY AUTOINCREMENT,"
           "  username      TEXT    UNIQUE NOT NULL,"
           "  password_hash TEXT    NOT NULL"
           ")");

    // D1：消息历史表——receiver 为空 = 广播，有值 = 私聊
    q.exec("CREATE TABLE IF NOT EXISTS messages ("
           "  id       INTEGER  PRIMARY KEY AUTOINCREMENT,"
           "  sender   TEXT     NOT NULL,"
           "  receiver TEXT,"
           "  content  TEXT     NOT NULL,"
           "  ts       DATETIME DEFAULT CURRENT_TIMESTAMP"
           ")");

    if (q.lastError().isValid())
        qCritical() << "建表失败:" << q.lastError().text();

    seedUsers();
}

void UserManager::seedUsers()
{
    // 仅首次（表为空）时插入预置账户，避免重复插入
    QSqlQuery countQ("SELECT COUNT(*) FROM users", db);
    if (countQ.next() && countQ.value(0).toInt() > 0)
        return;

    QSqlQuery ins(db);
    ins.prepare("INSERT OR IGNORE INTO users (username, password_hash) VALUES (?, ?)");

    // S2：预置密码以哈希形式写入，源码中不出现任何明文密码
    const QList<QPair<QString, QString>> defaults = {
        {"alice", hashPassword("alice123")},
        {"bob",   hashPassword("bob123")},
        {"carol", hashPassword("carol123")}
    };

    for (const auto &[name, hash] : defaults) {
        ins.addBindValue(name);
        ins.addBindValue(hash);
        if (!ins.exec())
            qWarning() << "插入预置用户失败:" << ins.lastError().text();
    }
}

bool UserManager::validateUser(const QString &username, const QString &passwordHash)
{
    // S1/S3：参数化查询防 SQL 注入；客户端传来的已是 SHA-256，直接比对
    QSqlQuery q(db);
    q.prepare("SELECT 1 FROM users WHERE username = ? AND password_hash = ?");
    q.addBindValue(username);
    q.addBindValue(passwordHash);
    q.exec();
    return q.next();
}

void UserManager::saveMessage(const QString &sender,
                              const QString &receiver,
                              const QString &content)
{
    // D1：持久化每条消息；receiver 为空时绑定 NULL 表示广播
    QSqlQuery q(db);
    q.prepare("INSERT INTO messages (sender, receiver, content) VALUES (?, ?, ?)");
    q.addBindValue(sender);
    // receiver 为空时传 QVariant() 让 SQLite 存 NULL，表示广播消息
    q.addBindValue(receiver.isEmpty() ? QVariant() : QVariant(receiver));
    q.addBindValue(content);
    if (!q.exec())
        qWarning() << "保存消息失败:" << q.lastError().text();
}
