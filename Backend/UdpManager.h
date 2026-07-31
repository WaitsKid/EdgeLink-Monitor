#pragma once

#include <QElapsedTimer>
#include <QHostAddress>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>
#include <QVariantList>
#include <qqmlintegration.h>

class UdpManager : public QObject
{
    Q_OBJECT
    QML_SINGLETON
    QML_NAMED_ELEMENT(UdpManager)

    Q_PROPERTY(bool bound READ bound NOTIFY boundChanged)
    Q_PROPERTY(bool discovering READ discovering NOTIFY discoveringChanged)
    Q_PROPERTY(quint16 localPort READ localPort NOTIFY boundChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int discoveredDeviceCount READ discoveredDeviceCount NOTIFY devicesChanged)
    Q_PROPERTY(int datagramCount READ datagramCount NOTIFY statisticsChanged)
    Q_PROPERTY(QString stateText READ stateText NOTIFY stateTextChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastSender READ lastSender NOTIFY statisticsChanged)
    Q_PROPERTY(int lastRoundTripMs READ lastRoundTripMs NOTIFY roundTripChanged)

    Q_PROPERTY(double temperature READ temperature NOTIFY sensorDataChanged)
    Q_PROPERTY(double humidity READ humidity NOTIFY sensorDataChanged)
    Q_PROPERTY(bool sensorValid READ sensorValid NOTIFY sensorDataChanged)
    Q_PROPERTY(QString sensorUpdatedAt READ sensorUpdatedAt NOTIFY sensorDataChanged)

public:
    explicit UdpManager(QObject *parent = nullptr);

    [[nodiscard]] bool bound() const;
    [[nodiscard]] bool discovering() const;
    [[nodiscard]] quint16 localPort() const;
    [[nodiscard]] QVariantList devices() const;
    [[nodiscard]] int discoveredDeviceCount() const;
    [[nodiscard]] int datagramCount() const;
    [[nodiscard]] QString stateText() const;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] QString lastSender() const;
    [[nodiscard]] int lastRoundTripMs() const;

    [[nodiscard]] double temperature() const;
    [[nodiscard]] double humidity() const;
    [[nodiscard]] bool sensorValid() const;
    [[nodiscard]] QString sensorUpdatedAt() const;

    Q_INVOKABLE bool startDiscovery(int timeoutMs = 3000);
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE void clearDevices();
    Q_INVOKABLE bool sendPing(const QString &host, int port = 5001);
    Q_INVOKABLE bool requestSensorSnapshot(const QString &host, int port = 5001);

signals:
    void boundChanged();
    void discoveringChanged();
    void devicesChanged();
    void statisticsChanged();
    void stateTextChanged();
    void lastErrorChanged();
    void roundTripChanged();
    void sensorDataChanged();

    void logMessage(const QString &direction, const QString &message);

private slots:
    void handleReadyRead();
    void handleSocketError(QAbstractSocket::SocketError error);
    void handleDiscoveryTimeout();
    void handlePingTimeout();

private:
    bool ensureBound();
    void setDiscovering(bool discovering);
    void setStateText(const QString &text);
    void setLastError(const QString &message);
    void processDatagram(const QByteArray &datagram,
                         const QHostAddress &senderAddress,
                         quint16 senderPort);
    void processDeviceAnnouncement(const QString &line,
                                   const QHostAddress &senderAddress,
                                   quint16 senderPort);
    void processPong(const QString &line,
                     const QHostAddress &senderAddress,
                     quint16 senderPort);
    void processSensorSnapshot(const QString &line);
    void upsertDevice(const QVariantMap &device);
    static QVariantMap parseFields(const QString &line);
    static QString formatUptime(qint64 milliseconds);

    QUdpSocket m_socket;
    QTimer m_discoveryTimer;
    QTimer m_pingTimeoutTimer;
    QElapsedTimer m_discoveryElapsed;
    QElapsedTimer m_pingElapsed;

    QVariantList m_devices;
    bool m_discovering = false;
    int m_datagramCount = 0;
    QString m_stateText = QStringLiteral("等待扫描");
    QString m_lastError;
    QString m_lastSender;
    QString m_pendingPingToken;
    QString m_pendingPingHost;
    int m_lastRoundTripMs = -1;

    double m_temperature = 0.0;
    double m_humidity = 0.0;
    bool m_sensorValid = false;
    QString m_sensorUpdatedAt;
};
