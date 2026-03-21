#ifndef CLIENT_H
#define CLIENT_H

#include <QMainWindow>
#include <QSslSocket>  // 替换 QTcpSocket，所有通信走 TLS 加密通道

namespace Ui {
class Client;
}

class Client : public QMainWindow
{
    Q_OBJECT
public:
    explicit Client(const QString &username, const QString &password,
                    QWidget *parent = nullptr);
    ~Client();

private slots:
    void connectToServer();
    void receiveMessage();
    void on_send_button_clicked();

    // TLS 握手完成后触发，握手成功才发 LOGIN
    void onEncrypted();
    void onConnectError(QAbstractSocket::SocketError error);
    void onDisconnected();
    // 证书验证失败时触发；有了受信 CA，正常情况下不应触发
    void onSslErrors(const QList<QSslError> &errors);

private:
    void processServerMessage(const QString &line);

    Ui::Client  *ui;
    QSslSocket  *socket;       // TLS socket，加密所有收发数据

    QString    username;
    QString    passwordHash;   // SHA-256 哈希，不保存明文
    QByteArray receiveBuffer;
};

#endif // CLIENT_H
