#ifndef WORKERTHREAD_H
#define WORKERTHREAD_H

#include <QThread>
#include <QTcpSocket>

class WorkerThread : public QThread
{
    Q_OBJECT
public:
    WorkerThread(QTcpSocket *socket, QObject *parent = nullptr);
signals:
    void messageReceived(QTcpSocket *socket, const QString &message);
protected:
    void run() override;
private slots:
    void readData();
    void socketDisconnected();
private:
    QTcpSocket *socket;
};

#endif // WORKERTHREAD_H
