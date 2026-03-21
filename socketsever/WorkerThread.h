#ifndef WORKERTHREAD_H
#define WORKERTHREAD_H

#include <QThread>
#include <QTcpSocket>

// WorkerThread 负责在独立事件循环中处理单个客户端连接的读写。
// 每个客户端连接对应一个 WorkerThread 实例。
class WorkerThread : public QThread
{
    Q_OBJECT
public:
    explicit WorkerThread(QTcpSocket *socket, QObject *parent = nullptr);

    void setUsername(const QString &name);
    QString getUsername() const;

    // S1/S3：供 Server 判断该连接是否已通过登录验证
    bool isAuthenticated() const { return !username.isEmpty(); }

signals:
    void messageReceived(QTcpSocket *socket, const QString &message);
    void clientDisconnected(QTcpSocket *socket);

protected:
    void run() override;

private slots:
    void readData();
    void socketDisconnected();

private:
    QTcpSocket *socket;
    QString    username;
    QByteArray receiveBuffer; // TCP 粘包缓冲：按 \n 切割完整消息行
};

#endif // WORKERTHREAD_H
