#pragma once

#include "TelemetryChartModel.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <qqmlintegration.h>

class QAbstractItemModel;

class TelemetryManager final : public QObject
{
    Q_OBJECT
    QML_SINGLETON
    QML_NAMED_ELEMENT(TelemetryManager)

    Q_PROPERTY(QVariantList recentSamples READ recentSamples NOTIFY samplesChanged)
    Q_PROPERTY(QVariantList recentAlarms READ recentAlarms NOTIFY alarmsChanged)
    Q_PROPERTY(QAbstractItemModel *chartModel READ chartModel CONSTANT)
    Q_PROPERTY(bool hasCurrentSample READ hasCurrentSample NOTIFY currentSampleChanged)
    Q_PROPERTY(double latestTemperature READ latestTemperature NOTIFY currentSampleChanged)
    Q_PROPERTY(double latestHumidity READ latestHumidity NOTIFY currentSampleChanged)
    Q_PROPERTY(QString latestProtocol READ latestProtocol NOTIFY currentSampleChanged)
    Q_PROPERTY(QString latestTimestamp READ latestTimestamp NOTIFY currentSampleChanged)
    Q_PROPERTY(int totalSampleCount READ totalSampleCount NOTIFY statisticsChanged)
    Q_PROPERTY(int activeAlarmCount READ activeAlarmCount NOTIFY statisticsChanged)
    Q_PROPERTY(int chartPointCount READ chartPointCount NOTIFY chartStatisticsChanged)
    Q_PROPERTY(double temperatureMinimum READ temperatureMinimum NOTIFY chartStatisticsChanged)
    Q_PROPERTY(double temperatureMaximum READ temperatureMaximum NOTIFY chartStatisticsChanged)
    Q_PROPERTY(double temperatureAverage READ temperatureAverage NOTIFY chartStatisticsChanged)
    Q_PROPERTY(double humidityMinimum READ humidityMinimum NOTIFY chartStatisticsChanged)
    Q_PROPERTY(double humidityMaximum READ humidityMaximum NOTIFY chartStatisticsChanged)
    Q_PROPERTY(double humidityAverage READ humidityAverage NOTIFY chartStatisticsChanged)
    Q_PROPERTY(bool databaseRecordingEnabled READ databaseRecordingEnabled WRITE setDatabaseRecordingEnabled NOTIFY databaseRecordingEnabledChanged)
    Q_PROPERTY(double temperatureHighThreshold READ temperatureHighThreshold WRITE setTemperatureHighThreshold NOTIFY thresholdsChanged)
    Q_PROPERTY(double humidityHighThreshold READ humidityHighThreshold WRITE setHumidityHighThreshold NOTIFY thresholdsChanged)
    Q_PROPERTY(QString databasePath READ databasePath CONSTANT)
    Q_PROPERTY(int retentionMinutes READ retentionMinutes CONSTANT)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit TelemetryManager(QObject *parent = nullptr);
    ~TelemetryManager() override;

    [[nodiscard]] QVariantList recentSamples() const;
    [[nodiscard]] QVariantList recentAlarms() const;
    [[nodiscard]] QAbstractItemModel *chartModel();
    [[nodiscard]] bool hasCurrentSample() const;
    [[nodiscard]] double latestTemperature() const;
    [[nodiscard]] double latestHumidity() const;
    [[nodiscard]] QString latestProtocol() const;
    [[nodiscard]] QString latestTimestamp() const;
    [[nodiscard]] int totalSampleCount() const;
    [[nodiscard]] int activeAlarmCount() const;
    [[nodiscard]] int chartPointCount() const;
    [[nodiscard]] double temperatureMinimum() const;
    [[nodiscard]] double temperatureMaximum() const;
    [[nodiscard]] double temperatureAverage() const;
    [[nodiscard]] double humidityMinimum() const;
    [[nodiscard]] double humidityMaximum() const;
    [[nodiscard]] double humidityAverage() const;
    [[nodiscard]] bool databaseRecordingEnabled() const;
    [[nodiscard]] double temperatureHighThreshold() const;
    [[nodiscard]] double humidityHighThreshold() const;
    [[nodiscard]] QString databasePath() const;
    [[nodiscard]] int retentionMinutes() const;
    [[nodiscard]] QString lastError() const;

    void setDatabaseRecordingEnabled(bool enabled);
    void setTemperatureHighThreshold(double threshold);
    void setHumidityHighThreshold(double threshold);

    Q_INVOKABLE bool recordSample(const QString &protocol,
                                  double temperature,
                                  double humidity);
    Q_INVOKABLE bool acknowledgeAlarm(qint64 alarmId);
    Q_INVOKABLE bool clearHistory();
    Q_INVOKABLE bool clearAcknowledgedAlarms();
    Q_INVOKABLE void reloadFromDatabase();
    Q_INVOKABLE bool openDatabaseDirectory();
    Q_INVOKABLE bool copyDatabasePath();
    Q_INVOKABLE void enforceRetentionNow();

signals:
    void samplesChanged();
    void alarmsChanged();
    void currentSampleChanged();
    void statisticsChanged();
    void chartStatisticsChanged();
    void databaseRecordingEnabledChanged();
    void thresholdsChanged();
    void lastErrorChanged();
    void alarmRaised(const QString &message);

private:
    bool openDatabase();
    bool initializeSchema();
    void loadSettings();
    void loadRecentSamples();
    void loadRecentAlarms();
    void refreshStatistics();
    void updateChartStatistics();
    void setLastError(const QString &message);
    bool saveSetting(const QString &key, const QString &value);
    QString readSetting(const QString &key, const QString &fallback) const;
    void appendLiveSample(const QVariantMap &sample,
                          qint64 timestampMs,
                          const QString &protocol,
                          double temperature,
                          double humidity);
    void evaluateAlarms(const QString &protocol,
                        double temperature,
                        double humidity,
                        const QString &timestamp);
    bool createAlarm(const QString &severity,
                     const QString &category,
                     const QString &message,
                     const QString &protocol,
                     double measuredValue,
                     double thresholdValue,
                     const QString &timestamp);
    void pruneDatabase();
    [[nodiscard]] QString retentionCutoffText() const;
    [[nodiscard]] qint64 retentionCutoffMs() const;

    QString m_connectionName;
    QString m_databasePath;
    QVariantList m_recentSamples;
    QVariantList m_recentAlarms;
    QString m_lastError;
    TelemetryChartModel m_chartModel;
    QTimer m_retentionTimer;

    bool m_hasCurrentSample = false;
    double m_latestTemperature = 0.0;
    double m_latestHumidity = 0.0;
    QString m_latestProtocol;
    QString m_latestTimestamp;
    int m_totalSampleCount = 0;
    int m_activeAlarmCount = 0;
    double m_temperatureMinimum = 0.0;
    double m_temperatureMaximum = 0.0;
    double m_temperatureAverage = 0.0;
    double m_humidityMinimum = 0.0;
    double m_humidityMaximum = 0.0;
    double m_humidityAverage = 0.0;
    bool m_databaseRecordingEnabled = true;
    double m_temperatureHighThreshold = 30.0;
    double m_humidityHighThreshold = 75.0;
    bool m_temperatureAlarmActive = false;
    bool m_humidityAlarmActive = false;
};
