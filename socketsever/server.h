#ifndef SERVER_H
#define SERVER_H

#include <QTcpServer>
#include <QMap>
#include <QSslCertificate>
#include <QSslKey>

class QTcpSocket;
class QSslSocket;
class WorkerThread;

class Server : public QTcpServer
{
    Q_OBJECT
public:
    explicit Server(QObject *parent = nullptr);

    // MainWindow 通过此方法判断证书是否加载成功，用于显示状态
    bool isSslReady() const;

protected:
    // 覆盖 incomingConnection：不立即将 socket 加入队列，
    // 而是先发起 SSL 握手，握手完成后再进入业务逻辑
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    // SSL 握手成功后触发，此时通道已加密，可以安全地创建 WorkerThread
    void onSocketEncrypted();

    void routeMessage(QTcpSocket *sender, const QString &message);
    void removeClient(QTcpSocket *socket);

private:
    void handleLogin(QTcpSocket *sender, const QString &message);
    void broadcastSystemMessage(const QString &text, QTcpSocket *exclude = nullptr);

    QSslCertificate serverCert; // 服务端 X.509 证书
    QSslKey         serverKey;  // 对应私钥
    QMap<QTcpSocket*, WorkerThread*> clients;
};

#endif // SERVER_H
