#pragma once

#include <QObject>
#include <QSerialPort>
#include <QStringList>
#include <QTimer>
#include <qqmlintegration.h>

class SerialManager : public QObject
{
    Q_OBJECT
    QML_SINGLETON
    QML_NAMED_ELEMENT(SerialManager)

    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString portName READ portName NOTIFY portNameChanged)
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

    Q_PROPERTY(bool wifiConnected READ wifiConnected NOTIFY networkStateChanged)
    Q_PROPERTY(bool wifiConnecting READ wifiConnecting NOTIFY networkStateChanged)
    Q_PROPERTY(QString wifiStateText READ wifiStateText NOTIFY networkStateChanged)
    Q_PROPERTY(QString wifiSsid READ wifiSsid NOTIFY networkStateChanged)
    Q_PROPERTY(QString wifiIp READ wifiIp NOTIFY networkStateChanged)
    Q_PROPERTY(int wifiRssi READ wifiRssi NOTIFY networkStateChanged)
    Q_PROPERTY(int tcpPort READ tcpPort NOTIFY networkStateChanged)

public:
    explicit SerialManager(QObject *parent = nullptr);

    [[nodiscard]] QStringList availablePorts() const;
    [[nodiscard]] bool connected() const;
    [[nodiscard]] QString portName() const;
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

    [[nodiscard]] bool wifiConnected() const;
    [[nodiscard]] bool wifiConnecting() const;
    [[nodiscard]] QString wifiStateText() const;
    [[nodiscard]] QString wifiSsid() const;
    [[nodiscard]] QString wifiIp() const;
    [[nodiscard]] int wifiRssi() const;
    [[nodiscard]] int tcpPort() const;

    Q_INVOKABLE void refreshPorts();
    Q_INVOKABLE bool connectPort(const QString &portName, qint32 baudRate = 115200);
    Q_INVOKABLE void disconnectPort();
    Q_INVOKABLE bool sendCommand(const QString &command);

    Q_INVOKABLE bool requestSensorReading();
    Q_INVOKABLE bool setSensorStreaming(bool enabled);

    Q_INVOKABLE bool setRelayState(bool enabled);
    Q_INVOKABLE bool toggleRelay();
    Q_INVOKABLE bool requestRelayStatus();

    Q_INVOKABLE bool configureWifi(const QString &ssid, const QString &password);
    Q_INVOKABLE bool requestWifiStatus();
    Q_INVOKABLE bool disconnectWifi();
    Q_INVOKABLE bool forgetWifi();

signals:
    void availablePortsChanged();
    void connectedChanged();
    void portNameChanged();
    void lastErrorChanged();

    void sensorDataChanged();
    void sensorStreamingChanged();

    void relayStateChanged();
    void relayCommandPendingChanged();
    void networkStateChanged();

    void lineReceived(const QString &line);
    void logMessage(const QString &direction, const QString &message);

private slots:
    void readAvailableData();
    void handleSerialError(QSerialPort::SerialPortError error);
    void handleRelayCommandTimeout();

private:
    void setLastError(const QString &message);
    bool writePayload(const QByteArray &payload);
    void processReceiveBuffer();
    void processProtocolLine(const QString &line);
    void processStatusLine(const QString &line);
    void processWifiLine(const QString &line);

    void updateRelayState(bool enabled);
    void beginRelayCommandWait();
    void finishRelayCommandWait();
    void resetDeviceState();

    QSerialPort m_serialPort;
    QTimer m_relayCommandTimer;
    QStringList m_availablePorts;
    QByteArray m_receiveBuffer;
    QString m_lastError;

    double m_temperature = 0.0;
    double m_humidity = 0.0;
    bool m_sensorValid = false;
    bool m_sensorStreaming = false;
    QString m_sensorUpdatedAt;

    bool m_relayOn = false;
    bool m_relayKnown = false;
    bool m_relayCommandPending = false;
    QString m_relayUpdatedAt;

    bool m_wifiConnected = false;
    bool m_wifiConnecting = false;
    QString m_wifiStateText = QStringLiteral("等待网络状态");
    QString m_wifiSsid;
    QString m_wifiIp;
    int m_wifiRssi = 0;
    int m_tcpPort = 5000;
};
