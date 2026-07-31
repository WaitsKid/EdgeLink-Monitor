#include "TcpManager.h"

#include <QDateTime>
#include <QtGlobal>

namespace {
constexpr int connectTimeoutMs = 5000;
constexpr int heartbeatTimeoutMs = 8000;
constexpr int maximumCommandQueueDepth = 64;
constexpr int duplicateWindowMs = 120;
constexpr int maximumReconnectDelayMs = 15000;
}

TcpManager::TcpManager(QObject *parent)
    : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected,
            this, &TcpManager::handleConnected);
    connect(&m_socket, &QTcpSocket::disconnected,
            this, &TcpManager::handleDisconnected);
    connect(&m_socket, &QTcpSocket::readyRead,
            this, &TcpManager::handleReadyRead);
    connect(&m_socket, &QTcpSocket::errorOccurred,
            this, &TcpManager::handleSocketError);

    m_connectTimeoutTimer.setSingleShot(true);
    m_connectTimeoutTimer.setInterval(connectTimeoutMs);
    connect(&m_connectTimeoutTimer, &QTimer::timeout,
            this, &TcpManager::handleConnectTimeout);

    m_heartbeatTimeoutTimer.setSingleShot(true);
    m_heartbeatTimeoutTimer.setInterval(heartbeatTimeoutMs);
    connect(&m_heartbeatTimeoutTimer, &QTimer::timeout,
            this, &TcpManager::handleHeartbeatTimeout);

    m_commandTimeoutTimer.setSingleShot(true);
    connect(&m_commandTimeoutTimer, &QTimer::timeout,
            this, &TcpManager::handleCommandTimeout);

    m_reconnectTimer.setSingleShot(true);
    connect(&m_reconnectTimer, &QTimer::timeout,
            this, &TcpManager::handleReconnectTimeout);

    m_reconnectCountdownTimer.setInterval(250);
    connect(&m_reconnectCountdownTimer, &QTimer::timeout,
            this, &TcpManager::updateReconnectCountdown);
}

bool TcpManager::connected() const
{
    return m_socket.state() == QAbstractSocket::ConnectedState;
}

bool TcpManager::connecting() const
{
    return m_connecting;
}

QString TcpManager::host() const
{
    return m_host;
}

quint16 TcpManager::port() const
{
    return m_port;
}

QString TcpManager::lastError() const
{
    return m_lastError;
}

double TcpManager::temperature() const
{
    return m_temperature;
}

double TcpManager::humidity() const
{
    return m_humidity;
}

bool TcpManager::sensorValid() const
{
    return m_sensorValid;
}

bool TcpManager::sensorStreaming() const
{
    return m_sensorStreaming;
}

QString TcpManager::sensorUpdatedAt() const
{
    return m_sensorUpdatedAt;
}

bool TcpManager::relayOn() const
{
    return m_relayOn;
}

bool TcpManager::relayKnown() const
{
    return m_relayKnown;
}

bool TcpManager::relayCommandPending() const
{
    return m_relayCommandPending;
}

QString TcpManager::relayUpdatedAt() const
{
    return m_relayUpdatedAt;
}

bool TcpManager::heartbeatHealthy() const
{
    return m_heartbeatHealthy;
}

QString TcpManager::lastHeartbeatAt() const
{
    return m_lastHeartbeatAt;
}

int TcpManager::roundTripMs() const
{
    return m_roundTripMs;
}

bool TcpManager::autoReconnectEnabled() const
{
    return m_autoReconnectEnabled;
}

bool TcpManager::reconnectScheduled() const
{
    return m_reconnectTimer.isActive();
}

int TcpManager::reconnectAttempt() const
{
    return m_reconnectAttempt;
}

int TcpManager::reconnectDelayMs() const
{
    return m_reconnectDelayMs;
}

int TcpManager::reconnectRemainingMs() const
{
    if (!reconnectScheduled() || m_reconnectDeadlineMs <= 0) {
        return 0;
    }

    return static_cast<int>(qMax<qint64>(0,
        m_reconnectDeadlineMs - QDateTime::currentMSecsSinceEpoch()));
}

QString TcpManager::connectionHealth() const
{
    if (connected()) {
        return m_heartbeatHealthy
                   ? QStringLiteral("连接正常")
                   : QStringLiteral("等待心跳");
    }

    if (m_connecting) {
        return m_reconnectAttempt > 0
                   ? QStringLiteral("自动重连中")
                   : QStringLiteral("正在连接");
    }

    if (reconnectScheduled()) {
        return QStringLiteral("重连等待");
    }

    return QStringLiteral("离线");
}

int TcpManager::commandQueueDepth() const
{
    return m_commandQueue.size() + (m_inFlightCommand.has_value() ? 1 : 0);
}

QString TcpManager::pendingCommand() const
{
    return m_inFlightCommand.has_value()
               ? m_inFlightCommand->command
               : QString();
}

qulonglong TcpManager::pendingSequence() const
{
    return m_inFlightCommand.has_value()
               ? m_inFlightCommand->sequence
               : 0;
}

qulonglong TcpManager::bytesSent() const
{
    return m_bytesSent;
}

qulonglong TcpManager::bytesReceived() const
{
    return m_bytesReceived;
}

qulonglong TcpManager::linesSent() const
{
    return m_linesSent;
}

qulonglong TcpManager::linesReceived() const
{
    return m_linesReceived;
}

qulonglong TcpManager::completedRequestCount() const
{
    return m_completedRequestCount;
}

qulonglong TcpManager::failedRequestCount() const
{
    return m_failedRequestCount;
}

qulonglong TcpManager::timeoutCount() const
{
    return m_timeoutCount;
}

qulonglong TcpManager::retryCount() const
{
    return m_retryCount;
}

qulonglong TcpManager::reconnectCount() const
{
    return m_reconnectCount;
}

qulonglong TcpManager::socketErrorCount() const
{
    return m_socketErrorCount;
}

qulonglong TcpManager::protocolErrorCount() const
{
    return m_protocolErrorCount;
}

qulonglong TcpManager::duplicateLineCount() const
{
    return m_duplicateLineCount;
}

bool TcpManager::connectToDevice(const QString &host, int port)
{
    const QString normalizedHost = host.trimmed();
    if (normalizedHost.isEmpty()) {
        setLastError(QStringLiteral("请输入 ESP32 的 IP 地址"));
        return false;
    }

    if (port <= 0 || port > 65535) {
        setLastError(QStringLiteral("TCP 端口必须位于 1 到 65535 之间"));
        return false;
    }

    cancelReconnect(true);
    clearTrackedCommands(false);

    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_manualDisconnect = true;
        m_socket.abort();
        m_manualDisconnect = false;
    }

    m_host = normalizedHost;
    m_port = static_cast<quint16>(port);
    m_receiveBuffer.clear();
    resetDeviceState();
    setLastError(QString());
    emit endpointChanged();

    beginConnection(true);
    return true;
}

void TcpManager::disconnectFromDevice()
{
    m_manualDisconnect = true;
    cancelReconnect(true);
    m_connectTimeoutTimer.stop();
    m_heartbeatTimeoutTimer.stop();
    clearTrackedCommands(false);
    setConnecting(false);

    if (m_socket.state() == QAbstractSocket::UnconnectedState) {
        resetDeviceState();
        m_manualDisconnect = false;
        emitHealthSignals();
        return;
    }

    m_socket.abort();
}

bool TcpManager::sendCommand(const QString &command)
{
    const QString normalizedCommand = command.trimmed();
    if (normalizedCommand.isEmpty()) {
        setLastError(QStringLiteral("发送内容不能为空"));
        return false;
    }

    return writeCommand(normalizedCommand);
}

bool TcpManager::requestPing()
{
    return enqueueTrackedCommand(QStringLiteral("PING"),
                                 QStringLiteral("PONG"),
                                 1600,
                                 1);
}

bool TcpManager::requestStatus()
{
    return enqueueTrackedCommand(QStringLiteral("STATUS"),
                                 QStringLiteral("STATUS:"),
                                 1800,
                                 1);
}

bool TcpManager::requestSensorReading()
{
    return enqueueTrackedCommand(QStringLiteral("READ_SENSOR"),
                                 QStringLiteral("SENSOR:"),
                                 2200,
                                 1);
}

bool TcpManager::setSensorStreaming(bool enabled)
{
    const QString command = enabled
                                ? QStringLiteral("SENSOR_STREAM_ON")
                                : QStringLiteral("SENSOR_STREAM_OFF");
    const QString expected = enabled
                                 ? QStringLiteral("SENSOR_STREAM:ON")
                                 : QStringLiteral("SENSOR_STREAM:OFF");
    return enqueueTrackedCommand(command, expected, 1800, 1);
}

bool TcpManager::setRelayState(bool enabled)
{
    if (m_relayCommandPending) {
        setLastError(QStringLiteral("上一条继电器命令仍在等待设备确认"));
        return false;
    }

    m_relayCommandPending = true;
    emit relayCommandPendingChanged();

    const bool queued = enqueueTrackedCommand(
        enabled ? QStringLiteral("RELAY_ON") : QStringLiteral("RELAY_OFF"),
        QStringLiteral("RELAY:"),
        1800,
        1);

    if (!queued) {
        m_relayCommandPending = false;
        emit relayCommandPendingChanged();
    }

    return queued;
}

bool TcpManager::toggleRelay()
{
    if (m_relayCommandPending) {
        setLastError(QStringLiteral("上一条继电器命令仍在等待设备确认"));
        return false;
    }

    m_relayCommandPending = true;
    emit relayCommandPendingChanged();

    const bool queued = enqueueTrackedCommand(QStringLiteral("RELAY_TOGGLE"),
                                              QStringLiteral("RELAY:"),
                                              1800,
                                              0);
    if (!queued) {
        m_relayCommandPending = false;
        emit relayCommandPendingChanged();
    }

    return queued;
}

bool TcpManager::requestRelayStatus()
{
    if (m_relayCommandPending) {
        setLastError(QStringLiteral("上一条继电器命令仍在等待设备确认"));
        return false;
    }

    m_relayCommandPending = true;
    emit relayCommandPendingChanged();

    const bool queued = enqueueTrackedCommand(QStringLiteral("RELAY_STATUS"),
                                              QStringLiteral("RELAY:"),
                                              1800,
                                              1);
    if (!queued) {
        m_relayCommandPending = false;
        emit relayCommandPendingChanged();
    }

    return queued;
}

bool TcpManager::enqueueTrackedCommand(const QString &command,
                                       const QString &expectedPrefix,
                                       int timeoutMs,
                                       int retries)
{
    if (!connected()) {
        setLastError(QStringLiteral("TCP 尚未连接，无法加入请求队列"));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    const QString normalizedCommand = command.trimmed();
    const QString normalizedExpected = expectedPrefix.trimmed();
    if (normalizedCommand.isEmpty() || normalizedExpected.isEmpty()) {
        setLastError(QStringLiteral("队列命令和预期响应不能为空"));
        return false;
    }

    if (commandQueueDepth() >= maximumCommandQueueDepth) {
        setLastError(QStringLiteral("TCP 请求队列已满"));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    PendingCommand pending;
    pending.sequence = m_nextSequence++;
    pending.command = normalizedCommand;
    pending.expectedPrefix = normalizedExpected;
    pending.timeoutMs = qBound(300, timeoutMs, 15000);
    pending.retriesRemaining = qBound(0, retries, 3);

    m_commandQueue.enqueue(pending);
    setLastError(QString());
    emit commandQueueChanged();
    emit logMessage(QStringLiteral("QUEUE"),
                    QStringLiteral("REQ #%1 已入队：%2")
                        .arg(pending.sequence)
                        .arg(pending.command));
    dispatchNextTrackedCommand();
    return true;
}

bool TcpManager::reconnectNow()
{
    if (m_host.isEmpty()) {
        setLastError(QStringLiteral("尚未保存 TCP 目标地址"));
        return false;
    }

    cancelReconnect(false);
    clearTrackedCommands(true);
    m_manualDisconnect = true;
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.abort();
    }
    m_manualDisconnect = false;

    if (m_reconnectAttempt == 0) {
        m_reconnectAttempt = 1;
    }
    emit reconnectStateChanged();
    QTimer::singleShot(0, this, [this]() { beginConnection(false); });
    return true;
}

void TcpManager::simulateConnectionDrop()
{
    if (!connected()) {
        setLastError(QStringLiteral("操作失败：TCP 当前未连接"));
        return;
    }

    emit logMessage(QStringLiteral("FAULT"),
                    QStringLiteral("TCP 连接已断开"));
    m_manualDisconnect = false;
    m_socket.abort();
}

void TcpManager::simulateHeartbeatTimeout()
{
    if (!connected()) {
        setLastError(QStringLiteral("操作失败：TCP 当前未连接"));
        return;
    }

    emit logMessage(QStringLiteral("FAULT"),
                    QStringLiteral("已模拟心跳超时"));
    handleHeartbeatTimeout();
}

void TcpManager::resetEngineeringStatistics()
{
    m_bytesSent = 0;
    m_bytesReceived = 0;
    m_linesSent = 0;
    m_linesReceived = 0;
    m_completedRequestCount = 0;
    m_failedRequestCount = 0;
    m_timeoutCount = 0;
    m_retryCount = 0;
    m_reconnectCount = 0;
    m_socketErrorCount = 0;
    m_protocolErrorCount = 0;
    m_duplicateLineCount = 0;
    emit statisticsChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("通信统计已清空"));
}

void TcpManager::setAutoReconnectEnabled(bool enabled)
{
    if (m_autoReconnectEnabled == enabled) {
        return;
    }

    m_autoReconnectEnabled = enabled;
    emit autoReconnectEnabledChanged();

    if (!enabled) {
        cancelReconnect(true);
        emit logMessage(QStringLiteral("SYSTEM"),
                        QStringLiteral("TCP 自动重连已关闭"));
    } else {
        emit logMessage(QStringLiteral("SYSTEM"),
                        QStringLiteral("TCP 自动重连已开启"));
        if (!connected() && !connecting() && !m_host.isEmpty()) {
            scheduleReconnect();
        }
    }

    emitHealthSignals();
}

void TcpManager::handleConnected()
{
    const bool recovered = m_reconnectAttempt > 0;

    m_connectTimeoutTimer.stop();
    m_reconnectTimer.stop();
    m_reconnectCountdownTimer.stop();
    m_reconnectDeadlineMs = 0;
    m_reconnectDelayMs = 0;
    setConnecting(false);
    setLastError(QString());

    if (recovered) {
        ++m_reconnectCount;
        emit statisticsChanged();
    }
    m_reconnectAttempt = 0;
    emit reconnectStateChanged();

    markHeartbeat();
    emit connectedChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    recovered
                        ? QStringLiteral("TCP 自动重连成功 %1:%2")
                              .arg(m_host)
                              .arg(m_port)
                        : QStringLiteral("TCP 已连接 %1:%2")
                              .arg(m_host)
                              .arg(m_port));

    enqueueTrackedCommand(QStringLiteral("STATUS"),
                          QStringLiteral("STATUS:"),
                          1800,
                          1);
    enqueueTrackedCommand(QStringLiteral("RELAY_STATUS"),
                          QStringLiteral("RELAY:"),
                          1800,
                          1);
    emitHealthSignals();
}

void TcpManager::handleDisconnected()
{
    const bool manual = m_manualDisconnect;
    m_manualDisconnect = false;

    m_connectTimeoutTimer.stop();
    m_heartbeatTimeoutTimer.stop();
    setConnecting(false);
    m_receiveBuffer.clear();
    clearTrackedCommands(!manual);
    resetDeviceState();
    emit connectedChanged();

    emit logMessage(QStringLiteral("SYSTEM"),
                    manual
                        ? QStringLiteral("TCP 已主动断开")
                        : QStringLiteral("TCP 连接异常断开"));

    if (!manual) {
        scheduleReconnect();
    }

    emitHealthSignals();
}

void TcpManager::handleReadyRead()
{
    const QByteArray chunk = m_socket.readAll();
    if (chunk.isEmpty()) {
        return;
    }

    m_bytesReceived += static_cast<qulonglong>(chunk.size());
    m_receiveBuffer.append(chunk);
    emit statisticsChanged();
    processReceiveBuffer();
}

void TcpManager::handleSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)

    if (m_manualDisconnect) {
        return;
    }

    ++m_socketErrorCount;
    emit statisticsChanged();
    setLastError(m_socket.errorString());
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
}

void TcpManager::handleConnectTimeout()
{
    if (!m_connecting) {
        return;
    }

    setConnecting(false);
    setLastError(QStringLiteral("TCP 连接超时，请检查 IP、端口和 Wi-Fi"));
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
    m_socket.abort();

    QTimer::singleShot(0, this, [this]() {
        if (!connected() && !connecting() && !reconnectScheduled()) {
            scheduleReconnect();
        }
    });
}

void TcpManager::handleHeartbeatTimeout()
{
    if (!connected()) {
        return;
    }

    if (m_heartbeatHealthy) {
        m_heartbeatHealthy = false;
        emit heartbeatChanged();
    }

    ++m_timeoutCount;
    emit statisticsChanged();
    setLastError(QStringLiteral("超过 8 秒未收到设备心跳，TCP 连接已关闭"));
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
    m_manualDisconnect = false;
    m_socket.abort();
    emitHealthSignals();
}

void TcpManager::handleCommandTimeout()
{
    if (!m_inFlightCommand.has_value()) {
        return;
    }

    if (m_inFlightCommand->retriesRemaining > 0 && connected()) {
        --m_inFlightCommand->retriesRemaining;
        ++m_retryCount;
        emit statisticsChanged();
        emit logMessage(QStringLiteral("RETRY"),
                        QStringLiteral("REQ #%1 超时重试：%2")
                            .arg(m_inFlightCommand->sequence)
                            .arg(m_inFlightCommand->command));

        if (writeCommand(m_inFlightCommand->command,
                         m_inFlightCommand->sequence)) {
            m_commandTimeoutTimer.start(m_inFlightCommand->timeoutMs);
            return;
        }
    }

    ++m_timeoutCount;
    emit statisticsChanged();
    failTrackedRequest(QStringLiteral("请求响应超时"));
}

void TcpManager::handleReconnectTimeout()
{
    m_reconnectCountdownTimer.stop();
    m_reconnectDeadlineMs = 0;
    m_reconnectDelayMs = 0;
    emit reconnectStateChanged();

    if (connected() || connecting() || !m_autoReconnectEnabled) {
        emitHealthSignals();
        return;
    }

    beginConnection(false);
}

void TcpManager::updateReconnectCountdown()
{
    emit reconnectStateChanged();
    emitHealthSignals();
}

void TcpManager::beginConnection(bool userInitiated)
{
    if (m_host.isEmpty() || connected() || connecting()) {
        return;
    }

    m_manualDisconnect = false;
    m_receiveBuffer.clear();
    resetDeviceState();
    setConnecting(true);
    setLastError(QString());

    emit logMessage(QStringLiteral("SYSTEM"),
                    userInitiated
                        ? QStringLiteral("正在连接 %1:%2")
                              .arg(m_host)
                              .arg(m_port)
                        : QStringLiteral("第 %1 次自动重连 %2:%3")
                              .arg(m_reconnectAttempt)
                              .arg(m_host)
                              .arg(m_port));

    m_socket.connectToHost(m_host, m_port);
    m_connectTimeoutTimer.start();
    emitHealthSignals();
}

void TcpManager::setConnecting(bool connecting)
{
    if (m_connecting == connecting) {
        return;
    }

    m_connecting = connecting;
    emit connectingChanged();
    emitHealthSignals();
}

void TcpManager::setLastError(const QString &message)
{
    if (m_lastError == message) {
        return;
    }

    m_lastError = message;
    emit lastErrorChanged();
}

bool TcpManager::writeCommand(const QString &command, qulonglong sequence)
{
    if (!connected()) {
        setLastError(QStringLiteral("TCP 尚未连接"));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    QByteArray payload = command.toUtf8();
    payload.append('\n');

    const qint64 writtenBytes = m_socket.write(payload);
    if (writtenBytes != payload.size()) {
        setLastError(m_socket.errorString());
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
        return false;
    }

    m_socket.flush();
    m_bytesSent += static_cast<qulonglong>(writtenBytes);
    ++m_linesSent;
    emit statisticsChanged();
    setLastError(QString());

    emit logMessage(QStringLiteral("TX"),
                    sequence > 0
                        ? QStringLiteral("[REQ #%1] %2")
                              .arg(sequence)
                              .arg(command)
                        : command);
    return true;
}

void TcpManager::processReceiveBuffer()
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
            ++m_linesReceived;
            emit statisticsChanged();

            if (isDuplicateLine(line)) {
                emit logMessage(QStringLiteral("FILTER"),
                                QStringLiteral("已过滤重复响应：%1").arg(line));
            } else {
                processProtocolLine(line);
                completeTrackedRequest(line);
                emit lineReceived(line);
                emit logMessage(QStringLiteral("RX"), line);
            }
        }

        newlineIndex = m_receiveBuffer.indexOf('\n');
    }

    constexpr qsizetype maximumBufferSize = 8192;
    if (m_receiveBuffer.size() > maximumBufferSize) {
        m_receiveBuffer.clear();
        ++m_protocolErrorCount;
        emit statisticsChanged();
        setLastError(QStringLiteral("TCP 接收缓存异常，已清空"));
        emit logMessage(QStringLiteral("ERROR"), m_lastError);
    }
}

void TcpManager::processProtocolLine(const QString &line)
{
    if (line.startsWith(QStringLiteral("HEARTBEAT:"))) {
        markHeartbeat();
        return;
    }

    if (line == QStringLiteral("PONG")) {
        if (m_pingTimer.isValid()) {
            const int elapsed = static_cast<int>(m_pingTimer.elapsed());
            if (m_roundTripMs != elapsed) {
                m_roundTripMs = elapsed;
                emit roundTripChanged();
            }
        }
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
        ++m_protocolErrorCount;
        emit statisticsChanged();
        return;
    }

    m_temperature = parsedTemperature;
    m_humidity = parsedHumidity;
    m_sensorValid = true;
    m_sensorUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    emit sensorDataChanged();
}

void TcpManager::processStatusLine(const QString &line)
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

void TcpManager::updateRelayState(bool enabled)
{
    m_relayOn = enabled;
    m_relayKnown = true;
    m_relayUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    emit relayStateChanged();
}

void TcpManager::finishRelayCommandWait()
{
    if (!m_relayCommandPending) {
        return;
    }

    m_relayCommandPending = false;
    emit relayCommandPendingChanged();
    setLastError(QString());
}

void TcpManager::markHeartbeat()
{
    m_heartbeatTimeoutTimer.start();
    m_lastHeartbeatAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));

    if (!m_heartbeatHealthy) {
        m_heartbeatHealthy = true;
    }

    emit heartbeatChanged();
    emitHealthSignals();
}

void TcpManager::resetDeviceState()
{
    const bool sensorChanged = m_sensorValid
                               || !m_sensorUpdatedAt.isEmpty()
                               || m_temperature != 0.0
                               || m_humidity != 0.0;
    const bool streamingChanged = m_sensorStreaming;
    const bool relayChanged = m_relayKnown
                              || m_relayOn
                              || !m_relayUpdatedAt.isEmpty();
    const bool pendingChanged = m_relayCommandPending;
    const bool heartbeatChangedValue = m_heartbeatHealthy
                                       || !m_lastHeartbeatAt.isEmpty();
    const bool roundTripChangedValue = m_roundTripMs != -1;

    m_temperature = 0.0;
    m_humidity = 0.0;
    m_sensorValid = false;
    m_sensorStreaming = false;
    m_sensorUpdatedAt.clear();

    m_relayOn = false;
    m_relayKnown = false;
    m_relayCommandPending = false;
    m_relayUpdatedAt.clear();

    m_heartbeatHealthy = false;
    m_lastHeartbeatAt.clear();
    m_roundTripMs = -1;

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
    if (heartbeatChangedValue) {
        emit heartbeatChanged();
    }
    if (roundTripChangedValue) {
        emit roundTripChanged();
    }
}

void TcpManager::dispatchNextTrackedCommand()
{
    if (!connected() || m_inFlightCommand.has_value() || m_commandQueue.isEmpty()) {
        return;
    }

    m_inFlightCommand = m_commandQueue.dequeue();
    emit commandQueueChanged();

    if (m_inFlightCommand->command == QStringLiteral("PING")) {
        m_pingTimer.restart();
    }

    if (!writeCommand(m_inFlightCommand->command,
                      m_inFlightCommand->sequence)) {
        failTrackedRequest(QStringLiteral("命令写入失败"));
        return;
    }

    m_commandTimeoutTimer.start(m_inFlightCommand->timeoutMs);
}

void TcpManager::completeTrackedRequest(const QString &line)
{
    if (!m_inFlightCommand.has_value()) {
        return;
    }

    if (!line.startsWith(m_inFlightCommand->expectedPrefix)) {
        return;
    }

    const qulonglong sequence = m_inFlightCommand->sequence;
    const QString command = m_inFlightCommand->command;
    m_commandTimeoutTimer.stop();
    m_inFlightCommand.reset();
    ++m_completedRequestCount;
    emit statisticsChanged();
    emit commandQueueChanged();
    emit logMessage(QStringLiteral("MATCH"),
                    QStringLiteral("REQ #%1 已匹配响应：%2")
                        .arg(sequence)
                        .arg(command));
    dispatchNextTrackedCommand();
}

void TcpManager::failTrackedRequest(const QString &reason)
{
    if (!m_inFlightCommand.has_value()) {
        return;
    }

    const qulonglong sequence = m_inFlightCommand->sequence;
    const QString command = m_inFlightCommand->command;
    const bool relayCommand = command.startsWith(QStringLiteral("RELAY_"));

    m_commandTimeoutTimer.stop();
    m_inFlightCommand.reset();
    ++m_failedRequestCount;
    emit statisticsChanged();
    emit commandQueueChanged();

    if (relayCommand) {
        finishRelayCommandWait();
    }

    setLastError(QStringLiteral("REQ #%1 %2：%3")
                     .arg(sequence)
                     .arg(command)
                     .arg(reason));
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
    dispatchNextTrackedCommand();
}

void TcpManager::clearTrackedCommands(bool countAsFailed)
{
    const int abandoned = commandQueueDepth();
    m_commandTimeoutTimer.stop();
    m_commandQueue.clear();
    m_inFlightCommand.reset();

    if (countAsFailed && abandoned > 0) {
        m_failedRequestCount += static_cast<qulonglong>(abandoned);
        emit statisticsChanged();
    }

    if (m_relayCommandPending) {
        m_relayCommandPending = false;
        emit relayCommandPendingChanged();
    }

    emit commandQueueChanged();
}

bool TcpManager::isDuplicateLine(const QString &line)
{
    if (line.startsWith(QStringLiteral("HEARTBEAT:"))) {
        return false;
    }

    const bool duplicate = m_duplicateTimer.isValid()
                           && m_duplicateTimer.elapsed() <= duplicateWindowMs
                           && line == m_lastProtocolLine;

    m_lastProtocolLine = line;
    m_duplicateTimer.restart();

    if (duplicate) {
        ++m_duplicateLineCount;
        emit statisticsChanged();
    }

    return duplicate;
}

void TcpManager::scheduleReconnect()
{
    if (!m_autoReconnectEnabled
        || m_manualDisconnect
        || m_host.isEmpty()
        || connected()
        || connecting()
        || reconnectScheduled()) {
        return;
    }

    ++m_reconnectAttempt;
    const int exponent = qMin(m_reconnectAttempt - 1, 4);
    m_reconnectDelayMs = qMin(1000 * (1 << exponent), maximumReconnectDelayMs);
    m_reconnectDeadlineMs = QDateTime::currentMSecsSinceEpoch() + m_reconnectDelayMs;

    m_reconnectTimer.start(m_reconnectDelayMs);
    m_reconnectCountdownTimer.start();
    emit reconnectStateChanged();
    emit logMessage(QStringLiteral("RECOVER"),
                    QStringLiteral("%1 ms 后进行第 %2 次自动重连")
                        .arg(m_reconnectDelayMs)
                        .arg(m_reconnectAttempt));
    emitHealthSignals();
}

void TcpManager::cancelReconnect(bool resetAttempt)
{
    const bool hadState = m_reconnectTimer.isActive()
                          || m_reconnectCountdownTimer.isActive()
                          || m_reconnectDelayMs != 0
                          || m_reconnectDeadlineMs != 0
                          || (resetAttempt && m_reconnectAttempt != 0);

    m_reconnectTimer.stop();
    m_reconnectCountdownTimer.stop();
    m_reconnectDelayMs = 0;
    m_reconnectDeadlineMs = 0;
    if (resetAttempt) {
        m_reconnectAttempt = 0;
    }

    if (hadState) {
        emit reconnectStateChanged();
    }
}

void TcpManager::emitHealthSignals()
{
    emit healthChanged();
}
