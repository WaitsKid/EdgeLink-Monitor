#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QQueue>
#include <QTcpSocket>
#include <QTimer>
#include <optional>
#include <qqmlintegration.h>

class TcpManager : public QObject
{
    Q_OBJECT
    QML_SINGLETON
    QML_NAMED_ELEMENT(TcpManager)

    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(bool connecting READ connecting NOTIFY connectingChanged)
    Q_PROPERTY(QString host READ host NOTIFY endpointChanged)
    Q_PROPERTY(quint16 port READ port NOTIFY endpointChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

    Q_PROPERTY(double temperature READ temperature NOTIFY sensorDataChanged)
    Q_PROPERTY(double humidity READ humidity NOTIFY sensorDataChanged)
    Q_PROPERTY(bool sensorValid READ sensorValid NOTIFY sensorDataChanged)
    Q_PROPERTY(bool sensorStreaming READ sensorStreaming NOTIFY sensorStreamingChanged)
    Q_PROPERTY(QString sensorUpdatedAt READ sensorUpdatedAt NOTIFY sensorDataChanged)

    Q_PROPERTY(bool relayOn READ relayOn NOTIFY relayStateChanged)
    Q_PROPERTY(bool relayKnown READ relayKnown NOTIFY relayStateChanged)
    Q_PROPERTY(bool relayCommandPending READ relayCommandPending NOTIFY relayCommandPendingChanged)
    Q_PROPERTY(QString relayUpdatedAt READ relayUpdatedAt NOTIFY relayStateChanged)

    Q_PROPERTY(bool heartbeatHealthy READ heartbeatHealthy NOTIFY heartbeatChanged)
    Q_PROPERTY(QString lastHeartbeatAt READ lastHeartbeatAt NOTIFY heartbeatChanged)
    Q_PROPERTY(int roundTripMs READ roundTripMs NOTIFY roundTripChanged)

    Q_PROPERTY(bool autoReconnectEnabled READ autoReconnectEnabled WRITE setAutoReconnectEnabled NOTIFY autoReconnectEnabledChanged)
    Q_PROPERTY(bool reconnectScheduled READ reconnectScheduled NOTIFY reconnectStateChanged)
    Q_PROPERTY(int reconnectAttempt READ reconnectAttempt NOTIFY reconnectStateChanged)
    Q_PROPERTY(int reconnectDelayMs READ reconnectDelayMs NOTIFY reconnectStateChanged)
    Q_PROPERTY(int reconnectRemainingMs READ reconnectRemainingMs NOTIFY reconnectStateChanged)
    Q_PROPERTY(QString connectionHealth READ connectionHealth NOTIFY healthChanged)

    Q_PROPERTY(int commandQueueDepth READ commandQueueDepth NOTIFY commandQueueChanged)
    Q_PROPERTY(QString pendingCommand READ pendingCommand NOTIFY commandQueueChanged)
    Q_PROPERTY(qulonglong pendingSequence READ pendingSequence NOTIFY commandQueueChanged)

    Q_PROPERTY(qulonglong bytesSent READ bytesSent NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong bytesReceived READ bytesReceived NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong linesSent READ linesSent NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong linesReceived READ linesReceived NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong completedRequestCount READ completedRequestCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong failedRequestCount READ failedRequestCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong timeoutCount READ timeoutCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong retryCount READ retryCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong reconnectCount READ reconnectCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong socketErrorCount READ socketErrorCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong protocolErrorCount READ protocolErrorCount NOTIFY statisticsChanged)
    Q_PROPERTY(qulonglong duplicateLineCount READ duplicateLineCount NOTIFY statisticsChanged)

public:
    explicit TcpManager(QObject *parent = nullptr);

    [[nodiscard]] bool connected() const;
    [[nodiscard]] bool connecting() const;
    [[nodiscard]] QString host() const;
    [[nodiscard]] quint16 port() const;
    [[nodiscard]] QString lastError() const;

    [[nodiscard]] double temperature() const;
    [[nodiscard]] double humidity() const;
    [[nodiscard]] bool sensorValid() const;
    [[nodiscard]] bool sensorStreaming() const;
    [[nodiscard]] QString sensorUpdatedAt() const;

    [[nodiscard]] bool relayOn() const;
    [[nodiscard]] bool relayKnown() const;
    [[nodiscard]] bool relayCommandPending() const;
    [[nodiscard]] QString relayUpdatedAt() const;

    [[nodiscard]] bool heartbeatHealthy() const;
    [[nodiscard]] QString lastHeartbeatAt() const;
    [[nodiscard]] int roundTripMs() const;

    [[nodiscard]] bool autoReconnectEnabled() const;
    [[nodiscard]] bool reconnectScheduled() const;
    [[nodiscard]] int reconnectAttempt() const;
    [[nodiscard]] int reconnectDelayMs() const;
    [[nodiscard]] int reconnectRemainingMs() const;
    [[nodiscard]] QString connectionHealth() const;

    [[nodiscard]] int commandQueueDepth() const;
    [[nodiscard]] QString pendingCommand() const;
    [[nodiscard]] qulonglong pendingSequence() const;

    [[nodiscard]] qulonglong bytesSent() const;
    [[nodiscard]] qulonglong bytesReceived() const;
    [[nodiscard]] qulonglong linesSent() const;
    [[nodiscard]] qulonglong linesReceived() const;
    [[nodiscard]] qulonglong completedRequestCount() const;
    [[nodiscard]] qulonglong failedRequestCount() const;
    [[nodiscard]] qulonglong timeoutCount() const;
    [[nodiscard]] qulonglong retryCount() const;
    [[nodiscard]] qulonglong reconnectCount() const;
    [[nodiscard]] qulonglong socketErrorCount() const;
    [[nodiscard]] qulonglong protocolErrorCount() const;
    [[nodiscard]] qulonglong duplicateLineCount() const;

    Q_INVOKABLE bool connectToDevice(const QString &host, int port = 5000);
    Q_INVOKABLE void disconnectFromDevice();
    Q_INVOKABLE bool sendCommand(const QString &command);

    Q_INVOKABLE bool requestPing();
    Q_INVOKABLE bool requestStatus();
    Q_INVOKABLE bool requestSensorReading();
    Q_INVOKABLE bool setSensorStreaming(bool enabled);
    Q_INVOKABLE bool setRelayState(bool enabled);
    Q_INVOKABLE bool toggleRelay();
    Q_INVOKABLE bool requestRelayStatus();

    Q_INVOKABLE bool enqueueTrackedCommand(const QString &command,
                                           const QString &expectedPrefix,
                                           int timeoutMs = 1800,
                                           int retries = 1);
    Q_INVOKABLE bool reconnectNow();
    Q_INVOKABLE void simulateConnectionDrop();
    Q_INVOKABLE void simulateHeartbeatTimeout();
    Q_INVOKABLE void resetEngineeringStatistics();

    void setAutoReconnectEnabled(bool enabled);

signals:
    void connectedChanged();
    void connectingChanged();
    void endpointChanged();
    void lastErrorChanged();

    void sensorDataChanged();
    void sensorStreamingChanged();
    void relayStateChanged();
    void relayCommandPendingChanged();
    void heartbeatChanged();
    void roundTripChanged();

    void autoReconnectEnabledChanged();
    void reconnectStateChanged();
    void healthChanged();
    void commandQueueChanged();
    void statisticsChanged();

    void lineReceived(const QString &line);
    void logMessage(const QString &direction, const QString &message);

private slots:
    void handleConnected();
    void handleDisconnected();
    void handleReadyRead();
    void handleSocketError(QAbstractSocket::SocketError error);
    void handleConnectTimeout();
    void handleHeartbeatTimeout();
    void handleCommandTimeout();
    void handleReconnectTimeout();
    void updateReconnectCountdown();

private:
    struct PendingCommand
    {
        qulonglong sequence = 0;
        QString command;
        QString expectedPrefix;
        int timeoutMs = 1800;
        int retriesRemaining = 1;
    };

    void beginConnection(bool userInitiated);
    void setConnecting(bool connecting);
    void setLastError(const QString &message);
    bool writeCommand(const QString &command, qulonglong sequence = 0);
    void processReceiveBuffer();
    void processProtocolLine(const QString &line);
    void processStatusLine(const QString &line);
    void updateRelayState(bool enabled);
    void finishRelayCommandWait();
    void markHeartbeat();
    void resetDeviceState();

    void dispatchNextTrackedCommand();
    void completeTrackedRequest(const QString &line);
    void failTrackedRequest(const QString &reason);
    void clearTrackedCommands(bool countAsFailed);
    bool isDuplicateLine(const QString &line);

    void scheduleReconnect();
    void cancelReconnect(bool resetAttempt);
    void emitHealthSignals();

    QTcpSocket m_socket;
    QTimer m_connectTimeoutTimer;
    QTimer m_heartbeatTimeoutTimer;
    QTimer m_commandTimeoutTimer;
    QTimer m_reconnectTimer;
    QTimer m_reconnectCountdownTimer;
    QElapsedTimer m_pingTimer;
    QElapsedTimer m_duplicateTimer;
    QByteArray m_receiveBuffer;

    QQueue<PendingCommand> m_commandQueue;
    std::optional<PendingCommand> m_inFlightCommand;
    qulonglong m_nextSequence = 1;

    QString m_host;
    quint16 m_port = 5000;
    QString m_lastError;
    bool m_connecting = false;
    bool m_manualDisconnect = false;

    double m_temperature = 0.0;
    double m_humidity = 0.0;
    bool m_sensorValid = false;
    bool m_sensorStreaming = false;
    QString m_sensorUpdatedAt;

    bool m_relayOn = false;
    bool m_relayKnown = false;
    bool m_relayCommandPending = false;
    QString m_relayUpdatedAt;

    bool m_heartbeatHealthy = false;
    QString m_lastHeartbeatAt;
    int m_roundTripMs = -1;

    bool m_autoReconnectEnabled = true;
    int m_reconnectAttempt = 0;
    int m_reconnectDelayMs = 0;
    qint64 m_reconnectDeadlineMs = 0;

    QString m_lastProtocolLine;

    qulonglong m_bytesSent = 0;
    qulonglong m_bytesReceived = 0;
    qulonglong m_linesSent = 0;
    qulonglong m_linesReceived = 0;
    qulonglong m_completedRequestCount = 0;
    qulonglong m_failedRequestCount = 0;
    qulonglong m_timeoutCount = 0;
    qulonglong m_retryCount = 0;
    qulonglong m_reconnectCount = 0;
    qulonglong m_socketErrorCount = 0;
    qulonglong m_protocolErrorCount = 0;
    qulonglong m_duplicateLineCount = 0;
};
