#include "ModbusTcpManager.h"

#include <QDateTime>
#include <QtGlobal>

namespace {
constexpr int inputRegisterStart = 0;
constexpr quint16 inputRegisterCount = 6;
constexpr int holdingRegisterStart = 0;
constexpr quint16 holdingRegisterCount = 3;
constexpr int coilStart = 0;
constexpr quint16 coilCount = 3;
constexpr int discreteInputStart = 0;
constexpr quint16 discreteInputCount = 4;
constexpr int minimumPollingIntervalMs = 500;
constexpr int maximumPollingIntervalMs = 10000;
}

ModbusTcpManager::ModbusTcpManager(QObject *parent)
    : QObject(parent)
{
    m_client.setTimeout(1200);
    m_client.setNumberOfRetries(1);

    connect(&m_client, &QModbusDevice::stateChanged,
            this, &ModbusTcpManager::handleStateChanged);
    connect(&m_client, &QModbusDevice::errorOccurred,
            this, &ModbusTcpManager::handleDeviceError);

    m_pollTimer.setInterval(m_pollIntervalMs);
    connect(&m_pollTimer, &QTimer::timeout,
            this, [this]() { pollNow(); });
}

bool ModbusTcpManager::connected() const
{
    return m_client.state() == QModbusDevice::ConnectedState;
}

bool ModbusTcpManager::connecting() const
{
    return m_client.state() == QModbusDevice::ConnectingState;
}

QString ModbusTcpManager::connectionState() const
{
    switch (m_client.state()) {
    case QModbusDevice::UnconnectedState:
        return QStringLiteral("未连接");
    case QModbusDevice::ConnectingState:
        return QStringLiteral("正在连接");
    case QModbusDevice::ConnectedState:
        return QStringLiteral("在线轮询");
    case QModbusDevice::ClosingState:
        return QStringLiteral("正在断开");
    }

    return QStringLiteral("未知状态");
}

QString ModbusTcpManager::host() const
{
    return m_host;
}

int ModbusTcpManager::port() const
{
    return m_port;
}

int ModbusTcpManager::serverAddress() const
{
    return m_serverAddress;
}

bool ModbusTcpManager::autoPolling() const
{
    return m_autoPolling;
}

int ModbusTcpManager::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

bool ModbusTcpManager::pollCycleActive() const
{
    return m_pollCycleActive;
}

bool ModbusTcpManager::requestPending() const
{
    return !m_replies.isEmpty();
}

double ModbusTcpManager::temperature() const
{
    return m_temperature;
}

double ModbusTcpManager::humidity() const
{
    return m_humidity;
}

bool ModbusTcpManager::sensorValid() const
{
    return m_sensorValid;
}

int ModbusTcpManager::rssi() const
{
    return m_rssi;
}

qulonglong ModbusTcpManager::uptimeSeconds() const
{
    return m_uptimeSeconds;
}

bool ModbusTcpManager::relayOn() const
{
    return m_relayOn;
}

bool ModbusTcpManager::displayAuto() const
{
    return m_displayAuto;
}

bool ModbusTcpManager::backlightOn() const
{
    return m_backlightOn;
}

bool ModbusTcpManager::temperatureAlarm() const
{
    return m_temperatureAlarm;
}

bool ModbusTcpManager::humidityAlarm() const
{
    return m_humidityAlarm;
}

bool ModbusTcpManager::sensorFault() const
{
    return m_sensorFault;
}

bool ModbusTcpManager::wifiConnected() const
{
    return m_wifiConnected;
}

double ModbusTcpManager::temperatureLimit() const
{
    return m_temperatureLimit;
}

double ModbusTcpManager::humidityLimit() const
{
    return m_humidityLimit;
}

int ModbusTcpManager::displayPage() const
{
    return m_displayPage;
}

QString ModbusTcpManager::displayPageName() const
{
    switch (m_displayPage) {
    case 0:
        return QStringLiteral("OVERVIEW");
    case 1:
        return QStringLiteral("NETWORK");
    case 2:
        return QStringLiteral("ALARM");
    case 3:
        return QStringLiteral("DIAGNOSTICS");
    default:
        return QStringLiteral("UNKNOWN");
    }
}

QString ModbusTcpManager::lastUpdatedAt() const
{
    return m_lastUpdatedAt;
}

QString ModbusTcpManager::lastError() const
{
    return m_lastError;
}

int ModbusTcpManager::roundTripMs() const
{
    return m_roundTripMs;
}

qulonglong ModbusTcpManager::requestCount() const
{
    return m_requestCount;
}

qulonglong ModbusTcpManager::successfulRequestCount() const
{
    return m_successfulRequestCount;
}

qulonglong ModbusTcpManager::failedRequestCount() const
{
    return m_failedRequestCount;
}

qulonglong ModbusTcpManager::readRequestCount() const
{
    return m_readRequestCount;
}

qulonglong ModbusTcpManager::writeRequestCount() const
{
    return m_writeRequestCount;
}

bool ModbusTcpManager::connectToDevice(const QString &host,
                                              int port,
                                              int serverAddress)
{
    const QString normalizedHost = host.trimmed();
    if (normalizedHost.isEmpty()) {
        setLastError(QStringLiteral("Modbus TCP 主机地址不能为空"));
        return false;
    }

    if (port <= 0 || port > 65535) {
        setLastError(QStringLiteral("Modbus TCP 端口必须位于 1 到 65535"));
        return false;
    }

    if (serverAddress <= 0 || serverAddress > 247) {
        setLastError(QStringLiteral("Modbus Unit ID 必须位于 1 到 247"));
        return false;
    }

    if (m_client.state() != QModbusDevice::UnconnectedState) {
        setLastError(QStringLiteral("请先断开当前 Modbus TCP 连接"));
        return false;
    }

    m_host = normalizedHost;
    m_port = port;
    m_serverAddress = serverAddress;
    emit endpointChanged();

    m_client.setConnectionParameter(QModbusDevice::NetworkAddressParameter,
                                    m_host);
    m_client.setConnectionParameter(QModbusDevice::NetworkPortParameter,
                                    m_port);
    setLastError(QString());

    emit logMessage(QStringLiteral("CONNECT"),
                    QStringLiteral("连接 %1:%2 · Unit ID %3")
                        .arg(m_host)
                        .arg(m_port)
                        .arg(m_serverAddress));

    if (!m_client.connectDevice()) {
        setLastError(m_client.errorString().isEmpty()
                         ? QStringLiteral("无法启动 Modbus TCP 连接")
                         : m_client.errorString());
        return false;
    }

    emit connectionChanged();
    return true;
}

void ModbusTcpManager::disconnectFromDevice()
{
    stopPolling();
    m_client.disconnectDevice();
    emit logMessage(QStringLiteral("DISCONNECT"),
                    QStringLiteral("用户主动断开 Modbus TCP"));
}

bool ModbusTcpManager::pollNow()
{
    if (!connected()) {
        setLastError(QStringLiteral("请先连接 Modbus TCP 设备"));
        return false;
    }

    if (m_pollCycleActive) {
        return false;
    }

    m_pollCycleActive = true;
    m_pollRepliesRemaining = 0;
    emit requestStateChanged();

    sendReadRequest(QModbusDataUnit::InputRegisters,
                    inputRegisterStart,
                    inputRegisterCount,
                    ReplyKind::InputRegisters);
    sendReadRequest(QModbusDataUnit::HoldingRegisters,
                    holdingRegisterStart,
                    holdingRegisterCount,
                    ReplyKind::HoldingRegisters);
    sendReadRequest(QModbusDataUnit::Coils,
                    coilStart,
                    coilCount,
                    ReplyKind::Coils);
    sendReadRequest(QModbusDataUnit::DiscreteInputs,
                    discreteInputStart,
                    discreteInputCount,
                    ReplyKind::DiscreteInputs);

    if (m_pollRepliesRemaining == 0) {
        m_pollCycleActive = false;
        emit requestStateChanged();
        return false;
    }

    emit logMessage(QStringLiteral("POLL"),
                    QStringLiteral("启动一轮 4 区数据采集"));
    return true;
}

bool ModbusTcpManager::writeRelay(bool enabled)
{
    return sendWriteRequest(QModbusDataUnit::Coils,
                            0,
                            enabled ? 1 : 0,
                            ReplyKind::WriteRelay);
}

bool ModbusTcpManager::writeDisplayAuto(bool enabled)
{
    return sendWriteRequest(QModbusDataUnit::Coils,
                            1,
                            enabled ? 1 : 0,
                            ReplyKind::WriteDisplayAuto);
}

bool ModbusTcpManager::writeBacklight(bool enabled)
{
    return sendWriteRequest(QModbusDataUnit::Coils,
                            2,
                            enabled ? 1 : 0,
                            ReplyKind::WriteBacklight);
}

bool ModbusTcpManager::writeTemperatureLimit(double value)
{
    if (value < -20.0 || value > 80.0) {
        setLastError(QStringLiteral("温度阈值必须位于 -20 到 80 °C"));
        return false;
    }

    const qint16 scaled = static_cast<qint16>(qRound(value * 10.0));
    return sendWriteRequest(QModbusDataUnit::HoldingRegisters,
                            0,
                            static_cast<quint16>(scaled),
                            ReplyKind::WriteTemperatureLimit);
}

bool ModbusTcpManager::writeHumidityLimit(double value)
{
    if (value < 0.0 || value > 100.0) {
        setLastError(QStringLiteral("湿度阈值必须位于 0 到 100 %RH"));
        return false;
    }

    return sendWriteRequest(QModbusDataUnit::HoldingRegisters,
                            1,
                            static_cast<quint16>(qRound(value * 10.0)),
                            ReplyKind::WriteHumidityLimit);
}

bool ModbusTcpManager::writeDisplayPage(int page)
{
    if (page < 0 || page > 3) {
        setLastError(QStringLiteral("HMI 页面寄存器必须位于 0 到 3"));
        return false;
    }

    return sendWriteRequest(QModbusDataUnit::HoldingRegisters,
                            2,
                            static_cast<quint16>(page),
                            ReplyKind::WriteDisplayPage);
}

void ModbusTcpManager::resetStatistics()
{
    m_requestCount = 0;
    m_successfulRequestCount = 0;
    m_failedRequestCount = 0;
    m_readRequestCount = 0;
    m_writeRequestCount = 0;
    m_roundTripMs = -1;
    emit statisticsChanged();
    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("Modbus 事务统计已清空"));
}

void ModbusTcpManager::setAutoPolling(bool enabled)
{
    if (m_autoPolling == enabled) {
        return;
    }

    m_autoPolling = enabled;
    emit pollingChanged();
    startPollingIfNeeded();
}

void ModbusTcpManager::setPollIntervalMs(int intervalMs)
{
    const int boundedInterval = qBound(minimumPollingIntervalMs,
                                       intervalMs,
                                       maximumPollingIntervalMs);
    if (m_pollIntervalMs == boundedInterval) {
        return;
    }

    m_pollIntervalMs = boundedInterval;
    m_pollTimer.setInterval(m_pollIntervalMs);
    emit pollingChanged();
}

void ModbusTcpManager::handleStateChanged(QModbusDevice::State state)
{
    emit connectionChanged();

    if (state == QModbusDevice::ConnectedState) {
        setLastError(QString());
        emit logMessage(QStringLiteral("ONLINE"),
                        QStringLiteral("Modbus TCP 已连接，开始轮询寄存器"));
        startPollingIfNeeded();
        pollNow();
        return;
    }

    if (state == QModbusDevice::UnconnectedState) {
        stopPolling();
        m_pollCycleActive = false;
        m_pollRepliesRemaining = 0;
        emit requestStateChanged();
        emit logMessage(QStringLiteral("OFFLINE"),
                        QStringLiteral("Modbus TCP 已断开"));
    }
}

void ModbusTcpManager::handleDeviceError(QModbusDevice::Error error)
{
    if (error == QModbusDevice::NoError) {
        return;
    }

    setLastError(m_client.errorString().isEmpty()
                     ? QStringLiteral("Modbus TCP 设备错误")
                     : m_client.errorString());
    emit logMessage(QStringLiteral("ERROR"), m_lastError);
}

void ModbusTcpManager::finishReply(QModbusReply *reply)
{
    if (!reply || !m_replies.contains(reply)) {
        if (reply) {
            reply->deleteLater();
        }
        return;
    }

    const ReplyContext context = m_replies.take(reply);
    m_roundTripMs = static_cast<int>(qMax<qint64>(0,
        QDateTime::currentMSecsSinceEpoch() - context.sentAtMs));

    const bool successful = reply->error() == QModbusDevice::NoError;
    if (successful) {
        setLastError(QString());
        ++m_successfulRequestCount;
        if (context.kind == ReplyKind::InputRegisters
            || context.kind == ReplyKind::HoldingRegisters
            || context.kind == ReplyKind::Coils
            || context.kind == ReplyKind::DiscreteInputs) {
            processReadReply(context, reply->result());
        } else {
            processWriteReply(context);
        }
    } else {
        ++m_failedRequestCount;
        const QString errorMessage = reply->errorString().isEmpty()
                                         ? QStringLiteral("Modbus 请求失败")
                                         : reply->errorString();
        setLastError(errorMessage);
        emit logMessage(QStringLiteral("ERROR"),
                        replyKindName(context.kind)
                            + QStringLiteral("：") + errorMessage);
    }

    if (context.pollRequest && m_pollRepliesRemaining > 0) {
        --m_pollRepliesRemaining;
        if (m_pollRepliesRemaining == 0) {
            m_pollCycleActive = false;
        }
    }

    emit requestStateChanged();
    emit statisticsChanged();
    reply->deleteLater();
}

void ModbusTcpManager::processReadReply(const ReplyContext &context,
                                        const QModbusDataUnit &unit)
{
    switch (context.kind) {
    case ReplyKind::InputRegisters: {
        if (unit.valueCount() < inputRegisterCount) {
            setLastError(QStringLiteral("输入寄存器返回长度不足"));
            return;
        }

        const quint16 statusBits = unit.value(5);
        const bool sensorHealthy = (statusBits & 0x0001U) != 0;
        const bool wifiOnline = (statusBits & 0x0002U) != 0;

        m_sensorValid = sensorHealthy;
        if (sensorHealthy) {
            m_temperature = static_cast<qint16>(unit.value(0)) / 10.0;
            m_humidity = unit.value(1) / 10.0;
        }

        m_rssi = static_cast<qint16>(unit.value(2));
        m_uptimeSeconds = (static_cast<qulonglong>(unit.value(3)) << 16U)
                          | static_cast<qulonglong>(unit.value(4));
        m_wifiConnected = wifiOnline;
        updateLastTimestamp();
        emit sensorDataChanged();
        emit deviceStateChanged();
        break;
    }
    case ReplyKind::HoldingRegisters:
        if (unit.valueCount() >= holdingRegisterCount) {
            m_temperatureLimit = static_cast<qint16>(unit.value(0)) / 10.0;
            m_humidityLimit = unit.value(1) / 10.0;
            m_displayPage = unit.value(2);
            updateLastTimestamp();
            emit deviceStateChanged();
        }
        break;
    case ReplyKind::Coils:
        if (unit.valueCount() >= coilCount) {
            m_relayOn = unit.value(0) != 0;
            m_displayAuto = unit.value(1) != 0;
            m_backlightOn = unit.value(2) != 0;
            updateLastTimestamp();
            emit deviceStateChanged();
        }
        break;
    case ReplyKind::DiscreteInputs:
        if (unit.valueCount() >= discreteInputCount) {
            m_temperatureAlarm = unit.value(0) != 0;
            m_humidityAlarm = unit.value(1) != 0;
            m_sensorFault = unit.value(2) != 0;
            m_wifiConnected = unit.value(3) != 0;
            if (m_sensorFault && m_sensorValid) {
                m_sensorValid = false;
                emit sensorDataChanged();
            }
            updateLastTimestamp();
            emit deviceStateChanged();
        }
        break;
    default:
        break;
    }

    emit logMessage(QStringLiteral("READ"),
                    replyKindName(context.kind)
                        + QStringLiteral("读取成功 · %1 ms").arg(m_roundTripMs));
}

void ModbusTcpManager::processWriteReply(const ReplyContext &context)
{
    switch (context.kind) {
    case ReplyKind::WriteRelay:
        m_relayOn = context.requestedValue != 0;
        break;
    case ReplyKind::WriteDisplayAuto:
        m_displayAuto = context.requestedValue != 0;
        break;
    case ReplyKind::WriteBacklight:
        m_backlightOn = context.requestedValue != 0;
        break;
    case ReplyKind::WriteTemperatureLimit:
        m_temperatureLimit = static_cast<qint16>(context.requestedValue) / 10.0;
        break;
    case ReplyKind::WriteHumidityLimit:
        m_humidityLimit = context.requestedValue / 10.0;
        break;
    case ReplyKind::WriteDisplayPage:
        m_displayPage = context.requestedValue;
        break;
    default:
        break;
    }

    updateLastTimestamp();
    emit deviceStateChanged();
    emit logMessage(QStringLiteral("WRITE"),
                    replyKindName(context.kind)
                        + QStringLiteral("写入成功 · %1 ms").arg(m_roundTripMs));

    QTimer::singleShot(80, this, [this]() {
        if (connected() && !m_pollCycleActive) {
            pollNow();
        }
    });
}

bool ModbusTcpManager::sendReadRequest(QModbusDataUnit::RegisterType type,
                                       int startAddress,
                                       quint16 valueCount,
                                       ReplyKind kind)
{
    if (!connected()) {
        return false;
    }

    const QModbusDataUnit unit(type, startAddress, valueCount);
    QModbusReply *reply = m_client.sendReadRequest(unit, m_serverAddress);
    if (!reply) {
        ++m_failedRequestCount;
        setLastError(m_client.errorString().isEmpty()
                         ? QStringLiteral("无法创建 Modbus 读取请求")
                         : m_client.errorString());
        emit statisticsChanged();
        return false;
    }

    ++m_requestCount;
    ++m_readRequestCount;
    ++m_pollRepliesRemaining;
    trackReply(reply, kind, 0, true);
    emit statisticsChanged();
    emit logMessage(QStringLiteral("TX"),
                    QStringLiteral("读取 %1 · 地址 %2 · 数量 %3")
                        .arg(registerTypeName(type))
                        .arg(startAddress)
                        .arg(valueCount));
    return true;
}

bool ModbusTcpManager::sendWriteRequest(QModbusDataUnit::RegisterType type,
                                        int address,
                                        quint16 value,
                                        ReplyKind kind)
{
    if (!connected()) {
        setLastError(QStringLiteral("请先连接 Modbus TCP 设备"));
        return false;
    }

    QModbusDataUnit unit(type, address, 1);
    unit.setValue(0, value);

    QModbusReply *reply = m_client.sendWriteRequest(unit, m_serverAddress);
    if (!reply) {
        ++m_failedRequestCount;
        setLastError(m_client.errorString().isEmpty()
                         ? QStringLiteral("无法创建 Modbus 写入请求")
                         : m_client.errorString());
        emit statisticsChanged();
        return false;
    }

    ++m_requestCount;
    ++m_writeRequestCount;
    trackReply(reply, kind, value, false);
    emit statisticsChanged();
    emit logMessage(QStringLiteral("TX"),
                    QStringLiteral("写入 %1 · 地址 %2 · 原始值 %3")
                        .arg(registerTypeName(type))
                        .arg(address)
                        .arg(value));
    return true;
}

void ModbusTcpManager::trackReply(QModbusReply *reply,
                                  ReplyKind kind,
                                  quint16 requestedValue,
                                  bool pollRequest)
{
    ReplyContext context;
    context.kind = kind;
    context.sentAtMs = QDateTime::currentMSecsSinceEpoch();
    context.requestedValue = requestedValue;
    context.pollRequest = pollRequest;
    m_replies.insert(reply, context);
    emit requestStateChanged();

    if (reply->isFinished()) {
        QTimer::singleShot(0, this, [this, reply]() { finishReply(reply); });
        return;
    }

    connect(reply, &QModbusReply::finished,
            this, [this, reply]() { finishReply(reply); });
}

void ModbusTcpManager::updateLastTimestamp()
{
    m_lastUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
}

void ModbusTcpManager::setLastError(const QString &message)
{
    if (m_lastError == message) {
        return;
    }

    m_lastError = message;
    emit lastErrorChanged();
}

void ModbusTcpManager::stopPolling()
{
    m_pollTimer.stop();
}

void ModbusTcpManager::startPollingIfNeeded()
{
    if (connected() && m_autoPolling) {
        m_pollTimer.start(m_pollIntervalMs);
    } else {
        m_pollTimer.stop();
    }
}

QString ModbusTcpManager::registerTypeName(QModbusDataUnit::RegisterType type) const
{
    switch (type) {
    case QModbusDataUnit::Coils:
        return QStringLiteral("Coils");
    case QModbusDataUnit::DiscreteInputs:
        return QStringLiteral("Discrete Inputs");
    case QModbusDataUnit::InputRegisters:
        return QStringLiteral("Input Registers");
    case QModbusDataUnit::HoldingRegisters:
        return QStringLiteral("Holding Registers");
    default:
        return QStringLiteral("Unknown");
    }
}

QString ModbusTcpManager::replyKindName(ReplyKind kind) const
{
    switch (kind) {
    case ReplyKind::InputRegisters:
        return QStringLiteral("输入寄存器 30001-30006");
    case ReplyKind::HoldingRegisters:
        return QStringLiteral("保持寄存器 40001-40003");
    case ReplyKind::Coils:
        return QStringLiteral("线圈 00001-00003");
    case ReplyKind::DiscreteInputs:
        return QStringLiteral("离散输入 10001-10004");
    case ReplyKind::WriteRelay:
        return QStringLiteral("继电器线圈 00001");
    case ReplyKind::WriteDisplayAuto:
        return QStringLiteral("自动轮播线圈 00002");
    case ReplyKind::WriteBacklight:
        return QStringLiteral("背光线圈 00003");
    case ReplyKind::WriteTemperatureLimit:
        return QStringLiteral("温度阈值 40001");
    case ReplyKind::WriteHumidityLimit:
        return QStringLiteral("湿度阈值 40002");
    case ReplyKind::WriteDisplayPage:
        return QStringLiteral("HMI 页面 40003");
    }

    return QStringLiteral("Modbus 请求");
}
