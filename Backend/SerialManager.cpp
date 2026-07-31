#include "SerialManager.h"

#include <QDateTime>
#include <QSerialPortInfo>

SerialManager::SerialManager(QObject *parent)
    : QObject(parent)
{
    connect(&m_serialPort, &QSerialPort::readyRead,
            this, &SerialManager::readAvailableData);
    connect(&m_serialPort, &QSerialPort::errorOccurred,
            this, &SerialManager::handleSerialError);

    m_relayCommandTimer.setSingleShot(true);
    m_relayCommandTimer.setInterval(1500);
    connect(&m_relayCommandTimer, &QTimer::timeout,
            this, &SerialManager::handleRelayCommandTimeout);

    refreshPorts();
}

QStringList SerialManager::availablePorts() const
{
    return m_availablePorts;
}

bool SerialManager::connected() const
{
    return m_serialPort.isOpen();
}

QString SerialManager::portName() const
{
    return m_serialPort.portName();
}

QString SerialManager::lastError() const
{
    return m_lastError;
}

double SerialManager::temperature() const
{
    return m_temperature;
}

double SerialManager::humidity() const
{
    return m_humidity;
}

bool SerialManager::sensorValid() const
{
    return m_sensorValid;
}

bool SerialManager::sensorStreaming() const
{
    return m_sensorStreaming;
}

QString SerialManager::sensorUpdatedAt() const
{
    return m_sensorUpdatedAt;
}

bool SerialManager::relayOn() const
{
    return m_relayOn;
}

bool SerialManager::relayKnown() const
{
    return m_relayKnown;
}

bool SerialManager::relayCommandPending() const
{
    return m_relayCommandPending;
}

QString SerialManager::relayUpdatedAt() const
{
    return m_relayUpdatedAt;
}

bool SerialManager::wifiConnected() const
{
    return m_wifiConnected;
}

bool SerialManager::wifiConnecting() const
{
    return m_wifiConnecting;
}

QString SerialManager::wifiStateText() const
{
    return m_wifiStateText;
}

QString SerialManager::wifiSsid() const
{
    return m_wifiSsid;
}

QString SerialManager::wifiIp() const
{
    return m_wifiIp;
}

int SerialManager::wifiRssi() const
{
    return m_wifiRssi;
}

int SerialManager::tcpPort() const
{
    return m_tcpPort;
}

void SerialManager::refreshPorts()
{
    QStringList ports;

    const auto portInfos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &portInfo : portInfos) {
        ports.append(portInfo.portName());
    }

    ports.sort(Qt::CaseInsensitive);

    if (ports == m_availablePorts) {
        return;
    }

    m_availablePorts = ports;
    emit availablePortsChanged();
}

bool SerialManager::connectPort(const QString &portName, qint32 baudRate)
{
    const QString normalizedPortName = portName.trimmed();
    if (normalizedPortName.isEmpty()) {
        setLastError(QStringLiteral("请选择串口"));
        return false;
    }

    if (m_serialPort.isOpen()) {
        disconnectPort();
    }

    m_serialPort.setPortName(normalizedPortName);
    m_serialPort.setBaudRate(baudRate);
    m_serialPort.setDataBits(QSerialPort::Data8);
    m_serialPort.setParity(QSerialPort::NoParity);
    m_serialPort.setStopBits(QSerialPort::OneStop);
    m_serialPort.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serialPort.open(QIODevice::ReadWrite)) {
        setLastError(m_serialPort.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        emit connectedChanged();
        return false;
    }

    m_receiveBuffer.clear();
    resetDeviceState();
    setLastError(QString());
    emit portNameChanged();
    emit connectedChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("已连接 %1，波特率 %2")
                        .arg(normalizedPortName)
                        .arg(baudRate));
    return true;
}

void SerialManager::disconnectPort()
{
    if (!m_serialPort.isOpen()) {
        return;
    }

    const QString disconnectedPortName = m_serialPort.portName();
    m_serialPort.close();
    m_receiveBuffer.clear();
    resetDeviceState();
    emit connectedChanged();
    emit portNameChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("已断开 %1").arg(disconnectedPortName));
}

bool SerialManager::sendCommand(const QString &command)
{
    if (!m_serialPort.isOpen()) {
        setLastError(QStringLiteral("串口尚未连接"));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    const QString normalizedCommand = command.trimmed();
    if (normalizedCommand.isEmpty()) {
        setLastError(QStringLiteral("发送内容不能为空"));
        return false;
    }

    QByteArray payload = normalizedCommand.toUtf8();
    payload.append('\n');

    if (!writePayload(payload)) {
        return false;
    }

    setLastError(QString());
    emit logMessage(QStringLiteral("TX"), normalizedCommand);
    return true;
}

bool SerialManager::requestSensorReading()
{
    return sendCommand(QStringLiteral("READ_SENSOR"));
}

bool SerialManager::setSensorStreaming(bool enabled)
{
    return sendCommand(enabled
                       ? QStringLiteral("SENSOR_STREAM_ON")
                       : QStringLiteral("SENSOR_STREAM_OFF"));
}

bool SerialManager::setRelayState(bool enabled)
{
    if (m_relayCommandPending) {
        setLastError(QStringLiteral("上一条继电器命令仍在等待设备确认"));
        return false;
    }

    if (!sendCommand(enabled
                     ? QStringLiteral("RELAY_ON")
                     : QStringLiteral("RELAY_OFF"))) {
        return false;
    }

    beginRelayCommandWait();
    return true;
}

bool SerialManager::toggleRelay()
{
    if (m_relayCommandPending) {
        setLastError(QStringLiteral("上一条继电器命令仍在等待设备确认"));
        return false;
    }

    if (!sendCommand(QStringLiteral("RELAY_TOGGLE"))) {
        return false;
    }

    beginRelayCommandWait();
    return true;
}

bool SerialManager::requestRelayStatus()
{
    if (m_relayCommandPending) {
        setLastError(QStringLiteral("上一条继电器命令仍在等待设备确认"));
        return false;
    }

    if (!sendCommand(QStringLiteral("RELAY_STATUS"))) {
        return false;
    }

    beginRelayCommandWait();
    return true;
}

bool SerialManager::configureWifi(const QString &ssid, const QString &password)
{
    if (!m_serialPort.isOpen()) {
        setLastError(QStringLiteral("请先通过 Serial 连接 ESP32"));
        return false;
    }

    const QString normalizedSsid = ssid.trimmed();
    if (normalizedSsid.isEmpty()) {
        setLastError(QStringLiteral("Wi-Fi 名称不能为空"));
        return false;
    }

    if (normalizedSsid.contains('\n') || normalizedSsid.contains('\r')
        || password.contains('\n') || password.contains('\r')) {
        setLastError(QStringLiteral("Wi-Fi 名称或密码不能包含换行符"));
        return false;
    }

    QByteArray payload;
    payload.append("WIFI_SSID:");
    payload.append(normalizedSsid.toUtf8());
    payload.append('\n');
    payload.append("WIFI_PASSWORD:");
    payload.append(password.toUtf8());
    payload.append('\n');
    payload.append("WIFI_CONNECT\n");

    if (!writePayload(payload)) {
        return false;
    }

    m_wifiConnecting = true;
    m_wifiConnected = false;
    m_wifiStateText = QStringLiteral("配置已发送，正在连接");
    m_wifiSsid = normalizedSsid;
    m_wifiIp.clear();
    m_wifiRssi = 0;
    emit networkStateChanged();

    setLastError(QString());
    emit logMessage(QStringLiteral("TX"),
                    QStringLiteral("WIFI_SSID:%1").arg(normalizedSsid));
    emit logMessage(QStringLiteral("TX"), QStringLiteral("WIFI_PASSWORD:<hidden>"));
    emit logMessage(QStringLiteral("TX"), QStringLiteral("WIFI_CONNECT"));
    return true;
}

bool SerialManager::requestWifiStatus()
{
    return sendCommand(QStringLiteral("WIFI_STATUS"));
}

bool SerialManager::disconnectWifi()
{
    return sendCommand(QStringLiteral("WIFI_DISCONNECT"));
}

bool SerialManager::forgetWifi()
{
    return sendCommand(QStringLiteral("WIFI_FORGET"));
}

void SerialManager::readAvailableData()
{
    m_receiveBuffer.append(m_serialPort.readAll());
    processReceiveBuffer();
}

void SerialManager::handleSerialError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError) {
        return;
    }

    setLastError(m_serialPort.errorString());
    emit logMessage(QStringLiteral("ERROR"), m_lastError);

    if (error == QSerialPort::ResourceError && m_serialPort.isOpen()) {
        m_serialPort.close();
        m_receiveBuffer.clear();
        resetDeviceState();
        emit connectedChanged();
        emit portNameChanged();
    }
}

void SerialManager::handleRelayCommandTimeout()
{
    if (!m_relayCommandPending) {
        return;
    }

    m_relayCommandPending = false;
    emit relayCommandPendingChanged();
    setLastError(QStringLiteral("继电器命令响应超时，请检查固件或接线"));
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
}

void SerialManager::setLastError(const QString &message)
{
    if (m_lastError == message) {
        return;
    }

    m_lastError = message;
    emit lastErrorChanged();
}

bool SerialManager::writePayload(const QByteArray &payload)
{
    const qint64 writtenBytes = m_serialPort.write(payload);
    if (writtenBytes != payload.size()) {
        setLastError(m_serialPort.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    if (!m_serialPort.flush()) {
        setLastError(m_serialPort.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    return true;
}

void SerialManager::processReceiveBuffer()
{
    qsizetype newlineIndex = m_receiveBuffer.indexOf('\n');

    while (newlineIndex >= 0) {
        QByteArray lineData = m_receiveBuffer.left(newlineIndex);
        m_receiveBuffer.remove(0, newlineIndex + 1);

        if (lineData.endsWith('\r')) {
            lineData.chop(1);
        }

        const QString line = QString::fromUtf8(lineData).trimmed();
        if (!line.isEmpty()) {
            processProtocolLine(line);
            emit lineReceived(line);
            emit logMessage(QStringLiteral("RX"), line);
        }

        newlineIndex = m_receiveBuffer.indexOf('\n');
    }

    constexpr qsizetype maximumBufferSize = 8192;
    if (m_receiveBuffer.size() > maximumBufferSize) {
        m_receiveBuffer.clear();
        setLastError(QStringLiteral("接收缓存异常，已清空"));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
    }
}

void SerialManager::processProtocolLine(const QString &line)
{
    if (line.startsWith(QStringLiteral("WIFI:"))) {
        processWifiLine(line);
        return;
    }

    if (line.startsWith(QStringLiteral("STATUS:"))) {
        processStatusLine(line);
    }

    if (line == QStringLiteral("SENSOR_STREAM:ON")) {
        if (!m_sensorStreaming) {
            m_sensorStreaming = true;
            emit sensorStreamingChanged();
        }
        return;
    }

    if (line == QStringLiteral("SENSOR_STREAM:OFF")) {
        if (m_sensorStreaming) {
            m_sensorStreaming = false;
            emit sensorStreamingChanged();
        }
        return;
    }

    if (line.startsWith(QStringLiteral("SENSOR:ERROR="))) {
        if (m_sensorValid) {
            m_sensorValid = false;
            emit sensorDataChanged();
        }
        return;
    }

    if (line == QStringLiteral("RELAY:ON")) {
        updateRelayState(true);
        finishRelayCommandWait();
        return;
    }

    if (line == QStringLiteral("RELAY:OFF")) {
        updateRelayState(false);
        finishRelayCommandWait();
        return;
    }

    if (line.startsWith(QStringLiteral("RELAY:ERROR="))) {
        finishRelayCommandWait();
        setLastError(line.mid(QStringLiteral("RELAY:ERROR=").size()));
        return;
    }

    if (!line.startsWith(QStringLiteral("SENSOR:"))) {
        return;
    }

    const QString payload = line.mid(QStringLiteral("SENSOR:").size());
    const QStringList fields = payload.split(';', Qt::SkipEmptyParts);

    bool temperatureOk = false;
    bool humidityOk = false;
    double parsedTemperature = 0.0;
    double parsedHumidity = 0.0;

    for (const QString &field : fields) {
        const qsizetype separatorIndex = field.indexOf('=');
        if (separatorIndex <= 0) {
            continue;
        }

        const QString key = field.left(separatorIndex).trimmed().toUpper();
        const QString value = field.mid(separatorIndex + 1).trimmed();

        if (key == QStringLiteral("TEMP")) {
            parsedTemperature = value.toDouble(&temperatureOk);
        } else if (key == QStringLiteral("HUM")) {
            parsedHumidity = value.toDouble(&humidityOk);
        }
    }

    if (!temperatureOk || !humidityOk) {
        return;
    }

    m_temperature = parsedTemperature;
    m_humidity = parsedHumidity;
    m_sensorValid = true;
    m_sensorUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    emit sensorDataChanged();
}

void SerialManager::processStatusLine(const QString &line)
{
    const QStringList fields = line.split(';', Qt::SkipEmptyParts);

    for (const QString &field : fields) {
        const qsizetype separatorIndex = field.indexOf('=');
        if (separatorIndex <= 0) {
            continue;
        }

        const QString key = field.left(separatorIndex).trimmed().toUpper();
        const QString value = field.mid(separatorIndex + 1).trimmed().toUpper();

        if (key == QStringLiteral("RELAY")) {
            if (value == QStringLiteral("ON")) {
                updateRelayState(true);
                finishRelayCommandWait();
            } else if (value == QStringLiteral("OFF")) {
                updateRelayState(false);
                finishRelayCommandWait();
            }
        }
    }
}

void SerialManager::processWifiLine(const QString &line)
{
    const QStringList fields = line.split(';', Qt::KeepEmptyParts);
    const QString state = fields.value(0).mid(QStringLiteral("WIFI:").size()).trimmed().toUpper();

    QString ssid = m_wifiSsid;
    QString ip = m_wifiIp;
    int rssi = m_wifiRssi;
    int tcpPortValue = m_tcpPort;
    QString reason;

    for (qsizetype index = 1; index < fields.size(); ++index) {
        const QString field = fields.at(index);
        const qsizetype separatorIndex = field.indexOf('=');
        if (separatorIndex <= 0) {
            continue;
        }

        const QString key = field.left(separatorIndex).trimmed().toUpper();
        const QString value = field.mid(separatorIndex + 1).trimmed();

        if (key == QStringLiteral("SSID")) {
            ssid = value;
        } else if (key == QStringLiteral("IP")) {
            ip = value;
        } else if (key == QStringLiteral("RSSI")) {
            rssi = value.toInt();
        } else if (key == QStringLiteral("TCP_PORT")) {
            tcpPortValue = value.toInt();
        } else if (key == QStringLiteral("REASON")) {
            reason = value;
        }
    }

    m_wifiSsid = ssid;
    m_tcpPort = tcpPortValue > 0 ? tcpPortValue : 5000;

    if (state == QStringLiteral("CONFIG")) {
        m_wifiStateText = QStringLiteral("ESP32 已接收网络配置字段");
        emit networkStateChanged();
        return;
    }

    if (state == QStringLiteral("CONNECTED")) {
        m_wifiConnected = true;
        m_wifiConnecting = false;
        m_wifiIp = ip;
        m_wifiRssi = rssi;
        m_wifiStateText = QStringLiteral("已连接，可切换到 TCP 页面");
        setLastError(QString());
    } else if (state == QStringLiteral("CONNECTING")) {
        m_wifiConnected = false;
        m_wifiConnecting = true;
        m_wifiIp.clear();
        m_wifiRssi = 0;
        m_wifiStateText = QStringLiteral("正在连接 Wi-Fi");
    } else if (state == QStringLiteral("UNCONFIGURED")) {
        m_wifiConnected = false;
        m_wifiConnecting = false;
        m_wifiSsid.clear();
        m_wifiIp.clear();
        m_wifiRssi = 0;
        m_wifiStateText = QStringLiteral("尚未配置 Wi-Fi");
    } else {
        m_wifiConnected = false;
        m_wifiConnecting = false;
        m_wifiIp.clear();
        m_wifiRssi = 0;
        m_wifiStateText = reason.isEmpty()
                                  ? QStringLiteral("Wi-Fi 未连接")
                                  : QStringLiteral("连接失败：%1").arg(reason);
    }

    emit networkStateChanged();
}

void SerialManager::updateRelayState(bool enabled)
{
    m_relayOn = enabled;
    m_relayKnown = true;
    m_relayUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    emit relayStateChanged();
}

void SerialManager::beginRelayCommandWait()
{
    m_relayCommandTimer.start();

    if (m_relayCommandPending) {
        return;
    }

    m_relayCommandPending = true;
    emit relayCommandPendingChanged();
}

void SerialManager::finishRelayCommandWait()
{
    m_relayCommandTimer.stop();

    if (!m_relayCommandPending) {
        return;
    }

    m_relayCommandPending = false;
    emit relayCommandPendingChanged();
    setLastError(QString());
}

void SerialManager::resetDeviceState()
{
    const bool streamingChanged = m_sensorStreaming;
    const bool sensorChanged = m_sensorValid
                               || !m_sensorUpdatedAt.isEmpty()
                               || m_temperature != 0.0
                               || m_humidity != 0.0;
    const bool relayChanged = m_relayKnown
                              || m_relayOn
                              || !m_relayUpdatedAt.isEmpty();
    const bool pendingChanged = m_relayCommandPending;

    m_temperature = 0.0;
    m_humidity = 0.0;
    m_sensorValid = false;
    m_sensorStreaming = false;
    m_sensorUpdatedAt.clear();

    m_relayOn = false;
    m_relayKnown = false;
    m_relayCommandPending = false;
    m_relayUpdatedAt.clear();
    m_relayCommandTimer.stop();

    if (sensorChanged) {
        emit sensorDataChanged();
    }
    if (streamingChanged) {
        emit sensorStreamingChanged();
    }
    if (relayChanged) {
        emit relayStateChanged();
    }
    if (pendingChanged) {
        emit relayCommandPendingChanged();
    }
}
