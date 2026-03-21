#include "client.h"
#include "ui_client.h"
#include <QCryptographicHash>
#include <QMessageBox>
#include <QSslConfiguration>
#include <QSslCertificate>
#include <QFile>

Client::Client(const QString &username, const QString &password, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::Client)
    , socket(new QSslSocket(this))      // TLS socket
    , username(username)
    , passwordHash(QCryptographicHash::hash(
          password.toUtf8(), QCryptographicHash::Sha256).toHex())
{
    ui->setupUi(this);
    setWindowTitle(QString("聊天室 — %1").arg(username));

    connect(ui->connect_button, &QPushButton::clicked, this, &Client::connectToServer);
    connect(socket, &QSslSocket::readyRead,    this, &Client::receiveMessage);
    connect(socket, &QSslSocket::disconnected, this, &Client::onDisconnected);
}

Client::~Client()
{
    delete ui;
}

void Client::connectToServer()
{
    if (socket->state() != QAbstractSocket::UnconnectedState)
        return;

    // 从 Qt 资源系统读取嵌入的 CA 证书
    QFile caFile(":/certs/certs/ca.crt");
    if (!caFile.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, "错误",
            "找不到 CA 证书资源，请先运行 generate_certs.bat 再重新编译。");
        return;
    }
    QSslCertificate caCert(caFile.readAll(), QSsl::Pem);

    // 只信任我们自己的 CA，不接受系统 CA 或其他任何证书
    QSslConfiguration config = QSslConfiguration::defaultConfiguration();
    config.setCaCertificates({caCert});
    socket->setSslConfiguration(config);

    // 证书验证失败时调用 onSslErrors（不再盲目 ignoreSslErrors）
    connect(socket, &QSslSocket::sslErrors,     this, &Client::onSslErrors);
    connect(socket, &QSslSocket::encrypted,     this, &Client::onEncrypted);
    connect(socket, &QSslSocket::errorOccurred, this, &Client::onConnectError);

    // connectToHostEncrypted 触发 TCP 连接 + TLS 握手；
    // 握手时会验证服务端证书是否由我们的 CA 签发，且 SAN 匹配 127.0.0.1
    socket->connectToHostEncrypted("127.0.0.1", 5555);
}

void Client::onSslErrors(const QList<QSslError> &errors)
{
    // 到这里说明证书验证真的失败了（非法证书 / 域名不匹配 / 证书过期等）
    // 不调用 ignoreSslErrors，让 Qt 自动中止握手
    QStringList msgs;
    for (const QSslError &e : errors)
        msgs << e.errorString();
    QMessageBox::critical(this, "TLS 证书验证失败",
        "连接被拒绝，原因：\n" + msgs.join("\n") +
        "\n\n请确认 generate_certs.bat 已运行且客户端重新编译。");
}

void Client::onEncrypted()
{
    // 此处 TLS 握手已完成，通道加密，抓包只能看到密文
    disconnect(socket, &QSslSocket::encrypted,     this, &Client::onEncrypted);
    disconnect(socket, &QSslSocket::errorOccurred, this, &Client::onConnectError);

    // 在加密通道内发送登录消息，哈希值和用户名均受 TLS 保护
    const QString loginMsg = QString("LOGIN:%1:%2\n").arg(username, passwordHash);
    socket->write(loginMsg.toUtf8());
    socket->flush();
}

void Client::onConnectError(QAbstractSocket::SocketError)
{
    disconnect(socket, &QSslSocket::encrypted,     this, &Client::onEncrypted);
    disconnect(socket, &QSslSocket::errorOccurred, this, &Client::onConnectError);
    QMessageBox::warning(this, "连接失败", socket->errorString());
}

void Client::onDisconnected()
{
    ui->receiver->appendPlainText("--- 与服务器的连接已断开 ---");
}

void Client::receiveMessage()
{
    receiveBuffer += socket->readAll();

    // 与服务端 WorkerThread 同样的逐行处理逻辑，解决 TCP 粘包
    while (receiveBuffer.contains('\n')) {
        int idx = receiveBuffer.indexOf('\n');
        QString line = QString::fromUtf8(receiveBuffer.left(idx)).trimmed();
        receiveBuffer.remove(0, idx + 1);
        if (!line.isEmpty())
            processServerMessage(line);
    }
}

void Client::processServerMessage(const QString &line)
{
    if (line.startsWith("LOGIN_OK:")) {
        // S1：服务端验证通过，告知用户登录成功
        ui->receiver->appendPlainText("--- 登录成功，欢迎 " + line.mid(9) + " ---");

    } else if (line.startsWith("LOGIN_FAIL:")) {
        // S1：服务端验证失败，弹窗提示并断开连接
        QMessageBox::warning(this, "登录失败", line.mid(11));
        socket->disconnectFromHost();

    } else if (line.startsWith("SYSTEM:")) {
        // 系统通知（上下线、服务器消息等）用 *** 区分
        ui->receiver->appendPlainText("*** " + line.mid(7) + " ***");

    } else if (line.startsWith("ERROR:")) {
        ui->receiver->appendPlainText("[错误] " + line.mid(6));

    } else {
        // 普通聊天消息：广播格式 "[sender]: msg"，私聊 "[私聊 from sender]: msg"
        // S4：消息中的发送方身份由服务端附加，客户端无法伪造
        ui->receiver->appendPlainText(line);
    }
}

void Client::on_send_button_clicked()
{
    const QString targetUser = ui->targetUserEdit->text().trimmed();
    const QString userInput  = ui->sender->toPlainText().trimmed();

    if (userInput.isEmpty()) {
        QMessageBox::warning(this, "提示", "消息内容不能为空。");
        return;
    }

    const QString message = targetUser.isEmpty()
        ? userInput
        : QString("@%1:%2").arg(targetUser, userInput);

    socket->write((message + "\n").toUtf8());
    socket->flush();
    ui->sender->clear();

    // 本地回显：让发送方在自己窗口也能看到刚发出的消息
    if (targetUser.isEmpty()) {
        // 广播：与其他人收到的格式一致 "[我]: 内容"
        ui->receiver->appendPlainText(QString("[我]: %1").arg(userInput));
    } else {
        // 私聊：显示发送方向，与接收方看到的 "[私聊 from xxx]" 对称
        ui->receiver->appendPlainText(
            QString("[私聊 to %1]: %2").arg(targetUser, userInput));
    }
}
