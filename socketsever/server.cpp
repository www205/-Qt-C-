#include "server.h"
#include "WorkerThread.h"
#include "UserManager.h"
#include <QTcpSocket>
#include <QSslSocket>
#include <QSslConfiguration>
#include <QFile>
#include <QDir>
#include <QCoreApplication>

Server::Server(QObject *parent)
    : QTcpServer(parent)
{
    // 诊断：首先确认 OpenSSL 运行时是否可用
    if (!QSslSocket::supportsSsl()) {
        qCritical() << "[SSL] OpenSSL 运行时不可用！"
                    << "请将 libssl-3-x64.dll 和 libcrypto-3-x64.dll 复制到 exe 目录。"
                    << "构建版本：" << QSslSocket::sslLibraryBuildVersionString()
                    << "运行版本：" << QSslSocket::sslLibraryVersionString();
        return;
    }

    // 证书搜索路径（优先级由高到低）：
    //   1. exe 所在目录          —— 部署场景
    //   2. exe/../certs/         —— build/debug/ 下运行时，上两级找到项目根
    //   3. exe/../../certs/      —— 同上，多一级兼容
    //   4. currentPath()/../certs/ —— Qt Creator 开发场景
    //   5. currentPath()/certs/   —— currentPath 就是项目根的情形
    const QString appDir  = QCoreApplication::applicationDirPath();
    const QString curDir  = QDir::currentPath();
    const QStringList searchDirs = {
        appDir,
        QDir::cleanPath(appDir   + "/../certs"),
        QDir::cleanPath(appDir   + "/../../certs"),
        QDir::cleanPath(appDir   + "/../../../certs"),     // build/debug → socketsever/
        QDir::cleanPath(appDir   + "/../../../../certs"),  // build/debug → chatroom/certs ✓
        QDir::cleanPath(curDir   + "/../certs"),
        QDir::cleanPath(curDir   + "/certs"),
        curDir,
    };

    qInfo() << "[SSL] 当前工作目录：" << curDir;
    qInfo() << "[SSL] exe 目录：" << appDir;

    for (const QString &dir : searchDirs) {
        const QString certPath = dir + "/server.crt";
        const QString keyPath  = dir + "/server.key";
        qInfo() << "[SSL] 尝试路径：" << dir
                << " crt存在:" << QFile::exists(certPath)
                << " key存在:" << QFile::exists(keyPath);

        QFile certFile(certPath);
        QFile keyFile (keyPath);
        if (!certFile.open(QIODevice::ReadOnly) || !keyFile.open(QIODevice::ReadOnly))
            continue;

        serverCert = QSslCertificate(certFile.readAll(), QSsl::Pem);
        serverKey  = QSslKey(keyFile.readAll(), QSsl::Rsa, QSsl::Pem);

        if (!serverCert.isNull() && !serverKey.isNull()) {
            qInfo() << "[SSL] 证书加载成功，路径：" << dir;
            break;
        }
        // 文件存在但解析失败，说明 PEM 格式有问题
        qWarning() << "[SSL] 文件解析失败（cert.isNull=" << serverCert.isNull()
                   << "key.isNull=" << serverKey.isNull() << "）路径：" << dir;
    }

    if (serverCert.isNull() || serverKey.isNull())
        qCritical() << "[SSL] 证书加载失败，请先运行 generate_certs.bat 并确认证书位置";
}

bool Server::isSslReady() const
{
    return !serverCert.isNull() && !serverKey.isNull();
}

void Server::incomingConnection(qintptr socketDescriptor)
{
    QSslSocket *sslSocket = new QSslSocket(this);

    sslSocket->setLocalCertificate(serverCert);
    sslSocket->setPrivateKey(serverKey);

    if (!sslSocket->setSocketDescriptor(socketDescriptor)) {
        sslSocket->deleteLater();
        return;
    }

    connect(sslSocket, &QSslSocket::encrypted,
            this, &Server::onSocketEncrypted);

    connect(sslSocket, &QSslSocket::sslErrors,
            this, [sslSocket](const QList<QSslError> &errors) {
        qWarning() << "[SSL] 握手错误:" << errors;
        sslSocket->disconnectFromHost();
        sslSocket->deleteLater();
    });

    sslSocket->startServerEncryption();
}

void Server::onSocketEncrypted()
{
    QSslSocket *sslSocket = qobject_cast<QSslSocket *>(sender());
    if (!sslSocket)
        return;

    WorkerThread *workerThread = new WorkerThread(sslSocket);
    connect(workerThread, &WorkerThread::finished,
            workerThread, &WorkerThread::deleteLater);
    connect(workerThread, &WorkerThread::messageReceived,
            this, &Server::routeMessage);
    connect(workerThread, &WorkerThread::clientDisconnected,
            this, &Server::removeClient);

    clients[sslSocket] = workerThread;
    workerThread->start();

    sslSocket->write("SYSTEM:请发送登录消息以进入聊天室\n");
    sslSocket->flush();
}

void Server::removeClient(QTcpSocket *socket)
{
    WorkerThread *thread = clients.value(socket);
    if (thread && thread->isAuthenticated()) {
        const QString leaving = thread->getUsername() + " 离开了聊天室";
        broadcastSystemMessage(leaving, socket);
        UserManager::getInstance().saveMessage("SYSTEM", "", leaving);
    }
    clients.remove(socket);
}

void Server::routeMessage(QTcpSocket *sender, const QString &message)
{
    if (message.startsWith("LOGIN:")) {
        handleLogin(sender, message);
        return;
    }

    WorkerThread *senderThread = clients.value(sender);
    if (!senderThread || !senderThread->isAuthenticated()) {
        sender->write("ERROR:请先登录\n");
        sender->flush();
        return;
    }

    const QString senderName = senderThread->getUsername();

    if (message.startsWith("@")) {
        int splitIdx = message.indexOf(":");
        if (splitIdx <= 1)
            return;

        const QString targetUser = message.mid(1, splitIdx - 1);
        const QString content    = message.mid(splitIdx + 1).trimmed();

        for (auto it = clients.cbegin(); it != clients.cend(); ++it) {
            if (it.value()->getUsername() == targetUser) {
                const QString display =
                    QString("[私聊 from %1]: %2").arg(senderName, content);
                it.key()->write((display + "\n").toUtf8());
                it.key()->flush();
                UserManager::getInstance().saveMessage(senderName, targetUser, content);
                return;
            }
        }
        sender->write(QStringLiteral("私聊失败：用户 [%1] 不存在或已下线\n")
                          .arg(targetUser).toUtf8());
        sender->flush();

    } else {
        const QString display = QString("[%1]: %2").arg(senderName, message);
        for (auto it = clients.cbegin(); it != clients.cend(); ++it) {
            if (it.key() != sender) {
                it.key()->write((display + "\n").toUtf8());
                it.key()->flush();
            }
        }
        UserManager::getInstance().saveMessage(senderName, "", message);
    }
}

void Server::handleLogin(QTcpSocket *sender, const QString &message)
{
    const QStringList parts = message.split(":");
    if (parts.size() != 3) {
        sender->write("LOGIN_FAIL:格式错误，应为 LOGIN:用户名:密码哈希\n");
        sender->flush();
        return;
    }

    const QString &username = parts[1].trimmed();
    const QString &hash     = parts[2].trimmed();

    if (username.isEmpty() || hash.isEmpty()) {
        sender->write("LOGIN_FAIL:用户名或密码不能为空\n");
        sender->flush();
        return;
    }

    for (auto it = clients.cbegin(); it != clients.cend(); ++it) {
        if (it.value()->getUsername() == username && it.key() != sender) {
            sender->write("LOGIN_FAIL:该账号已在其他地方登录\n");
            sender->flush();
            return;
        }
    }

    if (UserManager::getInstance().validateUser(username, hash)) {
        clients[sender]->setUsername(username);
        sender->write(("LOGIN_OK:" + username + "\n").toUtf8());
        sender->flush();

        const QString joined = username + " 加入了聊天室";
        broadcastSystemMessage(joined, sender);
        UserManager::getInstance().saveMessage("SYSTEM", "", joined);
    } else {
        sender->write("LOGIN_FAIL:用户名或密码错误\n");
        sender->flush();
    }
}

void Server::broadcastSystemMessage(const QString &text, QTcpSocket *exclude)
{
    const QByteArray msg = ("SYSTEM:" + text + "\n").toUtf8();
    for (auto it = clients.cbegin(); it != clients.cend(); ++it) {
        if (it.key() != exclude && it.value()->isAuthenticated()) {
            it.key()->write(msg);
            it.key()->flush();
        }
    }
}
