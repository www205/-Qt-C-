#include "WorkerThread.h"

// WorkerThread 是服务端逻辑，原文件误放在 socketclient/ 目录下，
// 现迁移至 socketsever/ 并补全 .h 中缺失的声明。

WorkerThread::WorkerThread(QTcpSocket *socket, QObject *parent)
    : QThread(parent), socket(socket)
{
    // 修复 R7（第二阶段）的前置：使用 Qt::QueuedConnection 保证跨线程信号安全。
    // socket 在主线程创建，connect 在主线程中调用，是安全的。
    // readData/socketDisconnected 将在子线程的事件循环中执行。
    connect(socket, &QTcpSocket::readyRead,
            this, &WorkerThread::readData,
            Qt::QueuedConnection);
    connect(socket, &QTcpSocket::disconnected,
            this, &WorkerThread::socketDisconnected,
            Qt::QueuedConnection);
}

void WorkerThread::run()
{
    // 启动子线程事件循环，使 socket 的信号/槽在此线程中处理
    exec();
}

void WorkerThread::readData()
{
    receiveBuffer += socket->readAll();

    // TCP 是流协议，单次 readAll() 可能含多条消息或半条消息。
    // 以 '\n' 为消息边界逐行切割，保证 Server 每次只处理一条完整消息。
    while (receiveBuffer.contains('\n')) {
        int idx = receiveBuffer.indexOf('\n');
        QString line = QString::fromUtf8(receiveBuffer.left(idx)).trimmed();
        receiveBuffer.remove(0, idx + 1);
        if (!line.isEmpty())
            emit messageReceived(socket, line);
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
    // R8：先通知 Server 从 clients map 中移除此 socket，
    // 再 deleteLater，避免 Server 持有悬空指针
    emit clientDisconnected(socket);
    socket->deleteLater();
    quit(); // 退出事件循环，线程结束后由 deleteLater 回收
}
