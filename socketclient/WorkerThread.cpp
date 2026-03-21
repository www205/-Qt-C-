#include "WorkerThread.h"

WorkerThread::WorkerThread(QTcpSocket *socket, QObject *parent)
    : QThread(parent), socket(socket)
{
    connect(socket, &QTcpSocket::readyRead, this, &WorkerThread::readData);
    connect(socket, &QTcpSocket::disconnected, this, &WorkerThread::socketDisconnected);
}

void WorkerThread::run()
{
    exec();
}

void WorkerThread::readData()
{
    QByteArray data = socket->readAll();
    QString message = QString::fromUtf8(data);

    // 检查消息格式是否为 "@用户名:消息内容" 的私密消息
    if (message.startsWith("@")) {
        emit messageReceived(socket, message);
    }
}

void WorkerThread::setUsername(const QString &name)
{
    username = name;
}

QString WorkerThread::getUsername() const
{
    return username;
}

void WorkerThread::socketDisconnected()
{
    socket->deleteLater();
    quit();
}
