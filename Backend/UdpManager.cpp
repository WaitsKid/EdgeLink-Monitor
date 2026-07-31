#include "UdpManager.h"

#include <QDateTime>
#include <QHostAddress>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QSet>

namespace {
constexpr quint16 discoveryPort = 5001;
constexpr int defaultDiscoveryTimeoutMs = 3000;
constexpr int pingTimeoutMs = 1500;
constexpr auto discoveryCommand = "EDGELINK_DISCOVER;PROTOCOL=1";
}

UdpManager::UdpManager(QObject *parent)
    : QObject(parent)
{
    m_discoveryTimer.setSingleShot(true);
    m_pingTimeoutTimer.setSingleShot(true);

    connect(&m_socket,
            &QUdpSocket::readyRead,
            this,
            &UdpManager::handleReadyRead);
    connect(&m_socket,
            &QUdpSocket::errorOccurred,
            this,
            &UdpManager::handleSocketError);
    connect(&m_discoveryTimer,
            &QTimer::timeout,
            this,
            &UdpManager::handleDiscoveryTimeout);
    connect(&m_pingTimeoutTimer,
            &QTimer::timeout,
            this,
            &UdpManager::handlePingTimeout);
}

bool UdpManager::bound() const
{
    return m_socket.state() == QAbstractSocket::BoundState;
}

bool UdpManager::discovering() const
{
    return m_discovering;
}

quint16 UdpManager::localPort() const
{
    return m_socket.localPort();
}

QVariantList UdpManager::devices() const
{
    return m_devices;
}

int UdpManager::discoveredDeviceCount() const
{
    return m_devices.size();
}

int UdpManager::datagramCount() const
{
    return m_datagramCount;
}

QString UdpManager::stateText() const
{
    return m_stateText;
}

QString UdpManager::lastError() const
{
    return m_lastError;
}

QString UdpManager::lastSender() const
{
    return m_lastSender;
}

int UdpManager::lastRoundTripMs() const
{
    return m_lastRoundTripMs;
}

double UdpManager::temperature() const
{
    return m_temperature;
}

double UdpManager::humidity() const
{
    return m_humidity;
}

bool UdpManager::sensorValid() const
{
    return m_sensorValid;
}

QString UdpManager::sensorUpdatedAt() const
{
    return m_sensorUpdatedAt;
}

bool UdpManager::startDiscovery(int timeoutMs)
{
    if (!ensureBound()) {
        return false;
    }

    clearDevices();
    setLastError(QString());
    setDiscovering(true);
    setStateText(QStringLiteral("正在广播扫描"));
    m_discoveryElapsed.restart();

    QSet<QHostAddress> broadcastAddresses;
    broadcastAddresses.insert(QHostAddress::Broadcast);

    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &networkInterface : interfaces) {
        const auto flags = networkInterface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp)
            || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }

        for (const QNetworkAddressEntry &entry : networkInterface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol
                || entry.broadcast().isNull()) {
                continue;
            }
            broadcastAddresses.insert(entry.broadcast());
        }
    }

    const QByteArray payload(discoveryCommand);
    int successfulBroadcasts = 0;
    for (const QHostAddress &broadcastAddress : broadcastAddresses) {
        if (m_socket.writeDatagram(payload, broadcastAddress, discoveryPort) >= 0) {
            ++successfulBroadcasts;
        }
    }

    if (successfulBroadcasts == 0) {
        setDiscovering(false);
        setStateText(QStringLiteral("广播发送失败"));
        setLastError(m_socket.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    const int effectiveTimeout = timeoutMs > 0
                                     ? timeoutMs
                                     : defaultDiscoveryTimeoutMs;
    m_discoveryTimer.start(effectiveTimeout);
    emit logMessage(QStringLiteral("TX"),
                    QStringLiteral("UDP 广播发现已发送，目标端口 %1，广播地址 %2 个")
                        .arg(discoveryPort)
                        .arg(successfulBroadcasts));
    return true;
}

void UdpManager::stopDiscovery()
{
    if (!m_discovering) {
        return;
    }

    m_discoveryTimer.stop();
    setDiscovering(false);
    setStateText(m_devices.isEmpty()
                     ? QStringLiteral("扫描已停止，未发现设备")
                     : QStringLiteral("扫描已停止，发现 %1 台设备").arg(m_devices.size()));
    emit logMessage(QStringLiteral("SYSTEM"), QStringLiteral("UDP 扫描已手动停止"));
}

void UdpManager::clearDevices()
{
    if (m_devices.isEmpty()) {
        return;
    }

    m_devices.clear();
    emit devicesChanged();
}

bool UdpManager::sendPing(const QString &host, int port)
{
    if (!ensureBound()) {
        return false;
    }

    const QHostAddress targetAddress(host.trimmed());
    if (targetAddress.isNull()) {
        setLastError(QStringLiteral("UDP 目标 IP 无效"));
        return false;
    }

    if (port < 1 || port > 65535) {
        setLastError(QStringLiteral("UDP 端口必须位于 1 到 65535 之间"));
        return false;
    }

    m_pendingPingToken = QString::number(QDateTime::currentMSecsSinceEpoch());
    m_pendingPingHost = targetAddress.toString();
    const QByteArray payload = QStringLiteral("EDGELINK_PING;TOKEN=%1")
                                   .arg(m_pendingPingToken)
                                   .toUtf8();

    if (m_socket.writeDatagram(payload,
                               targetAddress,
                               static_cast<quint16>(port)) < 0) {
        setLastError(m_socket.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    m_lastRoundTripMs = -1;
    emit roundTripChanged();
    m_pingElapsed.restart();
    m_pingTimeoutTimer.start(pingTimeoutMs);
    setLastError(QString());
    emit logMessage(QStringLiteral("TX"),
                    QStringLiteral("EDGELINK_PING → %1:%2")
                        .arg(targetAddress.toString())
                        .arg(port));
    return true;
}

bool UdpManager::requestSensorSnapshot(const QString &host, int port)
{
    if (!ensureBound()) {
        return false;
    }

    const QHostAddress targetAddress(host.trimmed());
    if (targetAddress.isNull()) {
        setLastError(QStringLiteral("UDP 目标 IP 无效"));
        return false;
    }

    if (port < 1 || port > 65535) {
        setLastError(QStringLiteral("UDP 端口必须位于 1 到 65535 之间"));
        return false;
    }

    const QByteArray payload("EDGELINK_SENSOR_REQUEST");
    if (m_socket.writeDatagram(payload,
                               targetAddress,
                               static_cast<quint16>(port)) < 0) {
        setLastError(m_socket.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    setLastError(QString());
    emit logMessage(QStringLiteral("TX"),
                    QStringLiteral("EDGELINK_SENSOR_REQUEST → %1:%2")
                        .arg(targetAddress.toString())
                        .arg(port));
    return true;
}

void UdpManager::handleReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(static_cast<qsizetype>(m_socket.pendingDatagramSize()));

        QHostAddress senderAddress;
        quint16 senderPort = 0;
        const qint64 bytesRead = m_socket.readDatagram(datagram.data(),
                                                       datagram.size(),
                                                       &senderAddress,
                                                       &senderPort);
        if (bytesRead < 0) {
            setLastError(m_socket.errorString());
            emit logMessage(QStringLiteral("ERROR"), m_lastError);
            continue;
        }

        datagram.resize(bytesRead);
        ++m_datagramCount;
        m_lastSender = QStringLiteral("%1:%2")
                           .arg(senderAddress.toString())
                           .arg(senderPort);
        emit statisticsChanged();
        processDatagram(datagram, senderAddress, senderPort);
    }
}

void UdpManager::handleSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    setLastError(m_socket.errorString());
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
}

void UdpManager::handleDiscoveryTimeout()
{
    setDiscovering(false);
    setStateText(m_devices.isEmpty()
                     ? QStringLiteral("扫描完成，未发现设备")
                     : QStringLiteral("扫描完成，发现 %1 台设备").arg(m_devices.size()));
    emit logMessage(QStringLiteral("SYSTEM"), m_stateText);
}

void UdpManager::handlePingTimeout()
{
    m_pendingPingToken.clear();
    m_pendingPingHost.clear();
    m_lastRoundTripMs = -1;
    emit roundTripChanged();
    setLastError(QStringLiteral("UDP PING 超时：数据报可能丢失或设备已离线"));
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
}

bool UdpManager::ensureBound()
{
    if (bound()) {
        return true;
    }

    if (!m_socket.bind(QHostAddress::AnyIPv4,
                       0,
                       QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        setLastError(QStringLiteral("UDP 监听失败：%1").arg(m_socket.errorString()));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    emit boundChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("UDP 本地监听端口：%1").arg(m_socket.localPort()));
    return true;
}

void UdpManager::setDiscovering(bool discovering)
{
    if (m_discovering == discovering) {
        return;
    }

    m_discovering = discovering;
    emit discoveringChanged();
}

void UdpManager::setStateText(const QString &text)
{
    if (m_stateText == text) {
        return;
    }

    m_stateText = text;
    emit stateTextChanged();
}

void UdpManager::setLastError(const QString &message)
{
    if (m_lastError == message) {
        return;
    }

    m_lastError = message;
    emit lastErrorChanged();
}

void UdpManager::processDatagram(const QByteArray &datagram,
                                 const QHostAddress &senderAddress,
                                 quint16 senderPort)
{
    const QString line = QString::fromUtf8(datagram).trimmed();
    if (line.isEmpty()) {
        return;
    }

    emit logMessage(QStringLiteral("RX"),
                    QStringLiteral("%1 ← %2:%3")
                        .arg(line)
                        .arg(senderAddress.toString())
                        .arg(senderPort));

    if (line.startsWith(QStringLiteral("EDGELINK_DEVICE;"))) {
        processDeviceAnnouncement(line, senderAddress, senderPort);
        return;
    }

    if (line.startsWith(QStringLiteral("EDGELINK_PONG;"))) {
        processPong(line, senderAddress, senderPort);
        return;
    }

    if (line.startsWith(QStringLiteral("EDGELINK_SENSOR;"))) {
        processSensorSnapshot(line);
        return;
    }

    if (line.startsWith(QStringLiteral("EDGELINK_SENSOR_ERROR;"))) {
        if (m_sensorValid) {
            m_sensorValid = false;
            emit sensorDataChanged();
        }
    }
}

void UdpManager::processDeviceAnnouncement(const QString &line,
                                           const QHostAddress &senderAddress,
                                           quint16 senderPort)
{
    QVariantMap fields = parseFields(line);
    const QString senderIp = senderAddress.toString();
    const QString id = fields.value(QStringLiteral("ID"), senderIp).toString();
    const QString ip = fields.value(QStringLiteral("IP"), senderIp).toString();
    const int tcpPort = fields.value(QStringLiteral("TCP_PORT"), 5000).toInt();
    const int modbusPort = fields.value(QStringLiteral("MODBUS_PORT"), 502).toInt();
    const int modbusUnit = fields.value(QStringLiteral("MODBUS_UNIT"), 1).toInt();
    const int udpPort = fields.value(QStringLiteral("UDP_PORT"), senderPort).toInt();
    const qint64 uptimeMs = fields.value(QStringLiteral("UPTIME"), 0).toLongLong();

    QVariantMap device;
    device.insert(QStringLiteral("id"), id);
    device.insert(QStringLiteral("name"),
                  fields.value(QStringLiteral("NAME"), QStringLiteral("EdgeLink Device")));
    device.insert(QStringLiteral("ip"), ip);
    device.insert(QStringLiteral("tcpPort"), tcpPort);
    device.insert(QStringLiteral("modbusPort"), modbusPort);
    device.insert(QStringLiteral("modbusUnit"), modbusUnit);
    device.insert(QStringLiteral("udpPort"), udpPort);
    device.insert(QStringLiteral("rssi"), fields.value(QStringLiteral("RSSI"), 0).toInt());
    device.insert(QStringLiteral("version"),
                  fields.value(QStringLiteral("VERSION"), QStringLiteral("unknown")));
    device.insert(QStringLiteral("uptimeMs"), uptimeMs);
    device.insert(QStringLiteral("uptimeText"), formatUptime(uptimeMs));
    device.insert(QStringLiteral("responseMs"),
                  m_discoveryElapsed.isValid()
                      ? static_cast<int>(m_discoveryElapsed.elapsed())
                      : -1);
    device.insert(QStringLiteral("lastSeen"),
                  QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")));

    upsertDevice(device);
    setStateText(QStringLiteral("已发现 %1 台设备").arg(m_devices.size()));
}

void UdpManager::processPong(const QString &line,
                             const QHostAddress &senderAddress,
                             quint16 senderPort)
{
    const QVariantMap fields = parseFields(line);
    const QString token = fields.value(QStringLiteral("TOKEN")).toString();
    if (token.isEmpty() || token != m_pendingPingToken) {
        return;
    }

    m_pingTimeoutTimer.stop();
    m_lastRoundTripMs = m_pingElapsed.isValid()
                            ? static_cast<int>(m_pingElapsed.elapsed())
                            : -1;
    m_pendingPingToken.clear();
    m_pendingPingHost.clear();
    setLastError(QString());
    emit roundTripChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("UDP 往返 %1 ms，响应来自 %2:%3")
                        .arg(m_lastRoundTripMs)
                        .arg(senderAddress.toString())
                        .arg(senderPort));
}

void UdpManager::processSensorSnapshot(const QString &line)
{
    const QVariantMap fields = parseFields(line);
    bool temperatureOk = false;
    bool humidityOk = false;
    const double parsedTemperature = fields.value(QStringLiteral("TEMP"))
                                         .toString()
                                         .toDouble(&temperatureOk);
    const double parsedHumidity = fields.value(QStringLiteral("HUM"))
                                      .toString()
                                      .toDouble(&humidityOk);

    if (!temperatureOk || !humidityOk) {
        m_sensorValid = false;
        emit sensorDataChanged();
        return;
    }

    m_temperature = parsedTemperature;
    m_humidity = parsedHumidity;
    m_sensorValid = true;
    m_sensorUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    emit sensorDataChanged();
}

void UdpManager::upsertDevice(const QVariantMap &device)
{
    const QString id = device.value(QStringLiteral("id")).toString();
    for (qsizetype index = 0; index < m_devices.size(); ++index) {
        const QVariantMap current = m_devices.at(index).toMap();
        if (current.value(QStringLiteral("id")).toString() != id) {
            continue;
        }

        m_devices[index] = device;
        emit devicesChanged();
        return;
    }

    m_devices.append(device);
    emit devicesChanged();
}

QVariantMap UdpManager::parseFields(const QString &line)
{
    QVariantMap fields;
    const QStringList parts = line.split(';', Qt::SkipEmptyParts);
    for (qsizetype index = 1; index < parts.size(); ++index) {
        const QString part = parts.at(index);
        const qsizetype separatorIndex = part.indexOf('=');
        if (separatorIndex <= 0) {
            continue;
        }

        const QString key = part.left(separatorIndex).trimmed().toUpper();
        const QString value = part.mid(separatorIndex + 1).trimmed();
        fields.insert(key, value);
    }
    return fields;
}

QString UdpManager::formatUptime(qint64 milliseconds)
{
    if (milliseconds < 0) {
        return QStringLiteral("--");
    }

    qint64 totalSeconds = milliseconds / 1000;
    const qint64 days = totalSeconds / 86400;
    totalSeconds %= 86400;
    const qint64 hours = totalSeconds / 3600;
    totalSeconds %= 3600;
    const qint64 minutes = totalSeconds / 60;
    const qint64 seconds = totalSeconds % 60;

    if (days > 0) {
        return QStringLiteral("%1天 %2:%3:%4")
            .arg(days)
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }

    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}
