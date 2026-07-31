#pragma once

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QModbusDataUnit>
#include <QModbusDevice>
#include <QModbusReply>
#include <QModbusTcpClient>
#include <qqmlintegration.h>

class ModbusTcpManager : public QObject
{
    Q_OBJECT
    QML_SINGLETON
    QML_NAMED_ELEMENT(ModbusTcpManager)

    Q_PROPERTY(bool connected READ connected NOTIFY connectionChanged)
    Q_PROPERTY(bool connecting READ connecting NOTIFY connectionChanged)
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY connectionChanged)
    Q_PROPERTY(QString host READ host NOTIFY endpointChanged)
    Q_PROPERTY(int port READ port NOTIFY endpointChanged)
    Q_PROPERTY(int serverAddress READ serverAddress NOTIFY endpointChanged)

    Q_PROPERTY(bool autoPolling READ autoPolling WRITE setAutoPolling NOTIFY pollingChanged)
    Q_PROPERTY(int pollIntervalMs READ pollIntervalMs WRITE setPollIntervalMs NOTIFY pollingChanged)
    Q_PROPERTY(bool pollCycleActive READ pollCycleActive NOTIFY requestStateChanged)
    Q_PROPERTY(bool requestPending READ requestPending NOTIFY requestStateChanged)

    Q_PROPERTY(double temperature READ temperature NOTIFY sensorDataChanged)
    Q_PROPERTY(double humidity READ humidity NOTIFY sensorDataChanged)
    Q_PROPERTY(bool sensorValid READ sensorValid NOTIFY sensorDataChanged)
    Q_PROPERTY(int rssi READ rssi NOTIFY deviceStateChanged)
    Q_PROPERTY(qulonglong uptimeSeconds READ uptimeSeconds NOTIFY deviceStateChanged)

    Q_PROPERTY(bool relayOn READ relayOn NOTIFY deviceStateChanged)
    Q_PROPERTY(bool displayAuto READ displayAuto NOTIFY deviceStateChanged)
    Q_PROPERTY(bool backlightOn READ backlightOn NOTIFY deviceStateChanged)
    Q_PROPERTY(bool temperatureAlarm READ temperatureAlarm NOTIFY deviceStateChanged)
    Q_PROPERTY(bool humidityAlarm READ humidityAlarm NOTIFY deviceStateChanged)
    Q_PROPERTY(bool sensorFault READ sensorFault NOTIFY deviceStateChanged)
    Q_PROPERTY(bool wifiConnected READ wifiConnected NOTIFY deviceStateChanged)

    Q_PROPERTY(double temperatureLimit READ temperatureLimit NOTIFY deviceStateChanged)
    Q_PROPERTY(double humidityLimit READ humidityLimit NOTIFY deviceStateChanged)
    Q_PROPERTY(int displayPage READ displayPage NOTIFY deviceStateChanged)
    Q_PROPERTY(QString displayPageName READ displayPageName NOTIFY deviceStateChanged)

    Q_PROPERTY(QString lastUpdatedAt READ lastUpdatedAt NOTIFY deviceStateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(int roundTripMs READ roundTripMs NOTIFY statisticsChanged)

    Q_PROPERTY(qulonglong requestCount READ requestCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong successfulRequestCount READ successfulRequestCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong failedRequestCount READ failedRequestCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong readRequestCount READ readRequestCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong writeRequestCount READ writeRequestCount NOTIFY statisticsChanged)

public:
    explicit ModbusTcpManager(QObject *parent = nullptr);

    [[nodiscard]] bool connected() const;
    [[nodiscard]] bool connecting() const;
    [[nodiscard]] QString connectionState() const;
    [[nodiscard]] QString host() const;
    [[nodiscard]] int port() const;
    [[nodiscard]] int serverAddress() const;

    [[nodiscard]] bool autoPolling() const;
    [[nodiscard]] int pollIntervalMs() const;
    [[nodiscard]] bool pollCycleActive() const;
    [[nodiscard]] bool requestPending() const;

    [[nodiscard]] double temperature() const;
    [[nodiscard]] double humidity() const;
    [[nodiscard]] bool sensorValid() const;
    [[nodiscard]] int rssi() const;
    [[nodiscard]] qulonglong uptimeSeconds() const;

    [[nodiscard]] bool relayOn() const;
    [[nodiscard]] bool displayAuto() const;
    [[nodiscard]] bool backlightOn() const;
    [[nodiscard]] bool temperatureAlarm() const;
    [[nodiscard]] bool humidityAlarm() const;
    [[nodiscard]] bool sensorFault() const;
    [[nodiscard]] bool wifiConnected() const;

    [[nodiscard]] double temperatureLimit() const;
    [[nodiscard]] double humidityLimit() const;
    [[nodiscard]] int displayPage() const;
    [[nodiscard]] QString displayPageName() const;

    [[nodiscard]] QString lastUpdatedAt() const;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] int roundTripMs() const;

    [[nodiscard]] qulonglong requestCount() const;
    [[nodiscard]] qulonglong successfulRequestCount() const;
    [[nodiscard]] qulonglong failedRequestCount() const;
    [[nodiscard]] qulonglong readRequestCount() const;
    [[nodiscard]] qulonglong writeRequestCount() const;

    Q_INVOKABLE bool connectToDevice(const QString &host,
                                     int port = 502,
                                     int serverAddress = 1);
    Q_INVOKABLE void disconnectFromDevice();
    Q_INVOKABLE bool pollNow();

    Q_INVOKABLE bool writeRelay(bool enabled);
    Q_INVOKABLE bool writeDisplayAuto(bool enabled);
    Q_INVOKABLE bool writeBacklight(bool enabled);
    Q_INVOKABLE bool writeTemperatureLimit(double value);
    Q_INVOKABLE bool writeHumidityLimit(double value);
    Q_INVOKABLE bool writeDisplayPage(int page);

    Q_INVOKABLE void resetStatistics();

    void setAutoPolling(bool enabled);
    void setPollIntervalMs(int intervalMs);

signals:
    void connectionChanged();
    void endpointChanged();
    void pollingChanged();
    void requestStateChanged();
    void sensorDataChanged();
    void deviceStateChanged();
    void lastErrorChanged();
    void statisticsChanged();
    void logMessage(const QString &direction, const QString &message);

private:
    enum class ReplyKind {
        InputRegisters,
        HoldingRegisters,
        Coils,
        DiscreteInputs,
        WriteRelay,
        WriteDisplayAuto,
        WriteBacklight,
        WriteTemperatureLimit,
        WriteHumidityLimit,
        WriteDisplayPage
    };

    struct ReplyContext {
        ReplyKind kind = ReplyKind::InputRegisters;
        qint64 sentAtMs = 0;
        quint16 requestedValue = 0;
        bool pollRequest = false;
    };

    void handleStateChanged(QModbusDevice::State state);
    void handleDeviceError(QModbusDevice::Error error);
    void finishReply(QModbusReply *reply);
    void processReadReply(const ReplyContext &context,
                          const QModbusDataUnit &unit);
    void processWriteReply(const ReplyContext &context);

    bool sendReadRequest(QModbusDataUnit::RegisterType type,
                         int startAddress,
                         quint16 valueCount,
                         ReplyKind kind);
    bool sendWriteRequest(QModbusDataUnit::RegisterType type,
                          int address,
                          quint16 value,
                          ReplyKind kind);
    void trackReply(QModbusReply *reply,
                    ReplyKind kind,
                    quint16 requestedValue,
                    bool pollRequest);
    void updateLastTimestamp();
    void setLastError(const QString &message);
    void stopPolling();
    void startPollingIfNeeded();
    QString registerTypeName(QModbusDataUnit::RegisterType type) const;
    QString replyKindName(ReplyKind kind) const;

    QModbusTcpClient m_client;
    QTimer m_pollTimer;
    QHash<QModbusReply *, ReplyContext> m_replies;

    QString m_host;
    int m_port = 502;
    int m_serverAddress = 1;
    bool m_autoPolling = true;
    int m_pollIntervalMs = 2000;
    bool m_pollCycleActive = false;
    int m_pollRepliesRemaining = 0;

    double m_temperature = 0.0;
    double m_humidity = 0.0;
    bool m_sensorValid = false;
    int m_rssi = 0;
    qulonglong m_uptimeSeconds = 0;

    bool m_relayOn = false;
    bool m_displayAuto = true;
    bool m_backlightOn = true;
    bool m_temperatureAlarm = false;
    bool m_humidityAlarm = false;
    bool m_sensorFault = false;
    bool m_wifiConnected = false;

    double m_temperatureLimit = 30.0;
    double m_humidityLimit = 75.0;
    int m_displayPage = 0;

    QString m_lastUpdatedAt;
    QString m_lastError;
    int m_roundTripMs = -1;

    qulonglong m_requestCount = 0;
    qulonglong m_successfulRequestCount = 0;
    qulonglong m_failedRequestCount = 0;
    qulonglong m_readRequestCount = 0;
    qulonglong m_writeRequestCount = 0;
};
