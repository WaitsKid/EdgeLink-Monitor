#include "TelemetryManager.h"

#include <QAbstractItemModel>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QtMath>

#include <limits>

namespace {
constexpr int maximumLiveSamples = 120;
constexpr int maximumVisibleAlarms = 100;
constexpr int retainedMinutes = 60;
constexpr qint64 retainedMilliseconds = retainedMinutes * 60LL * 1000LL;
constexpr double temperatureHysteresis = 1.0;
constexpr double humidityHysteresis = 3.0;
const QString timestampFormat = QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz");
}

TelemetryManager::TelemetryManager(QObject *parent)
    : QObject(parent)
    , m_chartModel(this)
{
    m_connectionName = QStringLiteral("edgelink_telemetry_%1")
                           .arg(reinterpret_cast<quintptr>(this));

    const QString dataDirectory = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);
    QDir directory;
    if (!directory.mkpath(dataDirectory)) {
        setLastError(QStringLiteral("无法创建数据目录：%1").arg(dataDirectory));
        return;
    }

    m_databasePath = QDir(dataDirectory).filePath(QStringLiteral("edgelink_monitor.db"));

    if (!openDatabase() || !initializeSchema()) {
        return;
    }

    loadSettings();
    pruneDatabase();
    reloadFromDatabase();

    m_retentionTimer.setInterval(60 * 1000);
    m_retentionTimer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_retentionTimer,
            &QTimer::timeout,
            this,
            &TelemetryManager::pruneDatabase);
    m_retentionTimer.start();
}

TelemetryManager::~TelemetryManager()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase database = QSqlDatabase::database(m_connectionName, false);
            database.close();
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

QVariantList TelemetryManager::recentSamples() const
{
    return m_recentSamples;
}

QVariantList TelemetryManager::recentAlarms() const
{
    return m_recentAlarms;
}

QAbstractItemModel *TelemetryManager::chartModel()
{
    return &m_chartModel;
}

bool TelemetryManager::hasCurrentSample() const
{
    return m_hasCurrentSample;
}

double TelemetryManager::latestTemperature() const
{
    return m_latestTemperature;
}

double TelemetryManager::latestHumidity() const
{
    return m_latestHumidity;
}

QString TelemetryManager::latestProtocol() const
{
    return m_latestProtocol;
}

QString TelemetryManager::latestTimestamp() const
{
    return m_latestTimestamp;
}

int TelemetryManager::totalSampleCount() const
{
    return m_totalSampleCount;
}

int TelemetryManager::activeAlarmCount() const
{
    return m_activeAlarmCount;
}

int TelemetryManager::chartPointCount() const
{
    return m_chartModel.rowCount();
}

double TelemetryManager::temperatureMinimum() const
{
    return m_temperatureMinimum;
}

double TelemetryManager::temperatureMaximum() const
{
    return m_temperatureMaximum;
}

double TelemetryManager::temperatureAverage() const
{
    return m_temperatureAverage;
}

double TelemetryManager::humidityMinimum() const
{
    return m_humidityMinimum;
}

double TelemetryManager::humidityMaximum() const
{
    return m_humidityMaximum;
}

double TelemetryManager::humidityAverage() const
{
    return m_humidityAverage;
}

bool TelemetryManager::databaseRecordingEnabled() const
{
    return m_databaseRecordingEnabled;
}

double TelemetryManager::temperatureHighThreshold() const
{
    return m_temperatureHighThreshold;
}

double TelemetryManager::humidityHighThreshold() const
{
    return m_humidityHighThreshold;
}

QString TelemetryManager::databasePath() const
{
    return m_databasePath;
}

int TelemetryManager::retentionMinutes() const
{
    return retainedMinutes;
}

QString TelemetryManager::lastError() const
{
    return m_lastError;
}

void TelemetryManager::setDatabaseRecordingEnabled(bool enabled)
{
    if (m_databaseRecordingEnabled == enabled) {
        return;
    }

    m_databaseRecordingEnabled = enabled;
    saveSetting(QStringLiteral("database_recording_enabled"),
                enabled ? QStringLiteral("1") : QStringLiteral("0"));
    emit databaseRecordingEnabledChanged();
}

void TelemetryManager::setTemperatureHighThreshold(double threshold)
{
    if (!qIsFinite(threshold) || threshold < -20.0 || threshold > 80.0
        || qFuzzyCompare(m_temperatureHighThreshold, threshold)) {
        return;
    }

    m_temperatureHighThreshold = threshold;
    m_temperatureAlarmActive = false;
    saveSetting(QStringLiteral("temperature_high_threshold"),
                QString::number(threshold, 'f', 1));
    emit thresholdsChanged();
}

void TelemetryManager::setHumidityHighThreshold(double threshold)
{
    if (!qIsFinite(threshold) || threshold < 0.0 || threshold > 100.0
        || qFuzzyCompare(m_humidityHighThreshold, threshold)) {
        return;
    }

    m_humidityHighThreshold = threshold;
    m_humidityAlarmActive = false;
    saveSetting(QStringLiteral("humidity_high_threshold"),
                QString::number(threshold, 'f', 1));
    emit thresholdsChanged();
}

bool TelemetryManager::recordSample(const QString &protocol,
                                    double temperature,
                                    double humidity)
{
    if (!qIsFinite(temperature) || !qIsFinite(humidity)
        || temperature < -40.0 || temperature > 100.0
        || humidity < 0.0 || humidity > 100.0) {
        setLastError(QStringLiteral("收到无效传感器数据，已拒绝记录"));
        return false;
    }

    setLastError(QString());

    const QString normalizedProtocol = protocol.trimmed().isEmpty()
                                           ? QStringLiteral("Unknown")
                                           : protocol.trimmed();
    const QDateTime now = QDateTime::currentDateTime();
    const QString timestamp = now.toString(timestampFormat);
    const qint64 timestampMs = now.toMSecsSinceEpoch();

    QVariantMap sample;
    sample.insert(QStringLiteral("id"), -1);
    sample.insert(QStringLiteral("protocol"), normalizedProtocol);
    sample.insert(QStringLiteral("temperature"), temperature);
    sample.insert(QStringLiteral("humidity"), humidity);
    sample.insert(QStringLiteral("timestamp"), timestamp);
    appendLiveSample(sample,
                     timestampMs,
                     normalizedProtocol,
                     temperature,
                     humidity);

    m_hasCurrentSample = true;
    m_latestTemperature = temperature;
    m_latestHumidity = humidity;
    m_latestProtocol = normalizedProtocol;
    m_latestTimestamp = timestamp;
    emit currentSampleChanged();

    bool databaseInserted = true;
    if (m_databaseRecordingEnabled && QSqlDatabase::contains(m_connectionName)) {
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        query.prepare(QStringLiteral(
            "INSERT INTO telemetry_samples(protocol, temperature, humidity, recorded_at) "
            "VALUES(?, ?, ?, ?)"));
        query.addBindValue(normalizedProtocol);
        query.addBindValue(temperature);
        query.addBindValue(humidity);
        query.addBindValue(timestamp);

        if (!query.exec()) {
            setLastError(QStringLiteral("写入历史数据失败：%1")
                             .arg(query.lastError().text()));
            databaseInserted = false;
        } else {
            ++m_totalSampleCount;
            emit statisticsChanged();
        }
    }

    evaluateAlarms(normalizedProtocol, temperature, humidity, timestamp);
    return databaseInserted;
}

bool TelemetryManager::acknowledgeAlarm(qint64 alarmId)
{
    if (alarmId <= 0 || !QSqlDatabase::contains(m_connectionName)) {
        return false;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QStringLiteral(
        "UPDATE alarm_events SET acknowledged = 1 WHERE id = ?"));
    query.addBindValue(alarmId);

    if (!query.exec()) {
        setLastError(QStringLiteral("确认报警失败：%1").arg(query.lastError().text()));
        return false;
    }

    loadRecentAlarms();
    refreshStatistics();
    setLastError(QString());
    return true;
}

bool TelemetryManager::clearHistory()
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return false;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec(QStringLiteral("DELETE FROM telemetry_samples"))) {
        setLastError(QStringLiteral("清空历史失败：%1").arg(query.lastError().text()));
        return false;
    }

    m_recentSamples.clear();
    m_chartModel.clear();
    m_totalSampleCount = 0;
    emit samplesChanged();
    emit statisticsChanged();
    updateChartStatistics();
    setLastError(QString());
    return true;
}

bool TelemetryManager::clearAcknowledgedAlarms()
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return false;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec(QStringLiteral(
            "DELETE FROM alarm_events WHERE acknowledged = 1"))) {
        setLastError(QStringLiteral("清理已确认报警失败：%1")
                         .arg(query.lastError().text()));
        return false;
    }

    loadRecentAlarms();
    refreshStatistics();
    setLastError(QString());
    return true;
}

void TelemetryManager::reloadFromDatabase()
{
    loadRecentSamples();
    loadRecentAlarms();
    refreshStatistics();
}

bool TelemetryManager::openDatabaseDirectory()
{
    if (m_databasePath.isEmpty()) {
        return false;
    }

    return QDesktopServices::openUrl(
        QUrl::fromLocalFile(QFileInfo(m_databasePath).absolutePath()));
}

bool TelemetryManager::copyDatabasePath()
{
    if (m_databasePath.isEmpty() || !QGuiApplication::clipboard()) {
        return false;
    }

    QGuiApplication::clipboard()->setText(m_databasePath);
    return true;
}

void TelemetryManager::enforceRetentionNow()
{
    pruneDatabase();
    loadRecentSamples();
    loadRecentAlarms();
    refreshStatistics();
}

bool TelemetryManager::openDatabase()
{
    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                       m_connectionName);
    database.setDatabaseName(m_databasePath);
    if (!database.open()) {
        setLastError(QStringLiteral("打开 SQLite 失败：%1")
                         .arg(database.lastError().text()));
        return false;
    }

    QSqlQuery pragma(database);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    pragma.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    pragma.exec(QStringLiteral("PRAGMA busy_timeout=3000"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys=ON"));
    return true;
}

bool TelemetryManager::initializeSchema()
{
    QSqlDatabase database = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(database);

    const QStringList statements {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS telemetry_samples("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "protocol TEXT NOT NULL,"
            "temperature REAL NOT NULL,"
            "humidity REAL NOT NULL,"
            "recorded_at TEXT NOT NULL)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_telemetry_time "
            "ON telemetry_samples(recorded_at DESC)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS alarm_events("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "severity TEXT NOT NULL,"
            "category TEXT NOT NULL,"
            "message TEXT NOT NULL,"
            "protocol TEXT NOT NULL,"
            "measured_value REAL NOT NULL,"
            "threshold_value REAL NOT NULL,"
            "recorded_at TEXT NOT NULL,"
            "acknowledged INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS idx_alarm_ack_time "
            "ON alarm_events(acknowledged, recorded_at DESC)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS monitor_settings("
            "setting_key TEXT PRIMARY KEY,"
            "setting_value TEXT NOT NULL)")
    };

    for (const QString &statement : statements) {
        if (!query.exec(statement)) {
            setLastError(QStringLiteral("初始化数据库失败：%1")
                             .arg(query.lastError().text()));
            return false;
        }
    }

    return true;
}

void TelemetryManager::loadSettings()
{
    bool ok = false;
    const double temperatureThreshold = readSetting(
        QStringLiteral("temperature_high_threshold"),
        QStringLiteral("30.0")).toDouble(&ok);
    if (ok) {
        m_temperatureHighThreshold = temperatureThreshold;
    }

    const double humidityThreshold = readSetting(
        QStringLiteral("humidity_high_threshold"),
        QStringLiteral("75.0")).toDouble(&ok);
    if (ok) {
        m_humidityHighThreshold = humidityThreshold;
    }

    m_databaseRecordingEnabled = readSetting(
        QStringLiteral("database_recording_enabled"),
        QStringLiteral("1")) != QStringLiteral("0");
}

void TelemetryManager::loadRecentSamples()
{
    m_recentSamples.clear();
    m_chartModel.clear();

    if (!QSqlDatabase::contains(m_connectionName)) {
        emit samplesChanged();
        updateChartStatistics();
        return;
    }

    const QString cutoff = retentionCutoffText();
    QSqlDatabase database = QSqlDatabase::database(m_connectionName);

    QVector<TelemetryChartModel::Sample> chartSamples;
    QSqlQuery chartQuery(database);
    chartQuery.prepare(QStringLiteral(
        "SELECT protocol, temperature, humidity, recorded_at "
        "FROM telemetry_samples WHERE recorded_at >= ? "
        "ORDER BY recorded_at ASC"));
    chartQuery.addBindValue(cutoff);

    if (!chartQuery.exec()) {
        setLastError(QStringLiteral("读取曲线历史失败：%1")
                         .arg(chartQuery.lastError().text()));
    } else {
        while (chartQuery.next()) {
            const QDateTime timestamp = QDateTime::fromString(
                chartQuery.value(3).toString(), timestampFormat);
            if (!timestamp.isValid()) {
                continue;
            }

            TelemetryChartModel::Sample sample;
            sample.timestampMs = timestamp.toMSecsSinceEpoch();
            sample.protocol = chartQuery.value(0).toString();
            sample.temperature = chartQuery.value(1).toDouble();
            sample.humidity = chartQuery.value(2).toDouble();
            chartSamples.append(sample);
        }
    }
    m_chartModel.replaceSamples(chartSamples);

    QSqlQuery listQuery(database);
    listQuery.prepare(QStringLiteral(
        "SELECT id, protocol, temperature, humidity, recorded_at "
        "FROM telemetry_samples WHERE recorded_at >= ? "
        "ORDER BY id DESC LIMIT ?"));
    listQuery.addBindValue(cutoff);
    listQuery.addBindValue(maximumLiveSamples);

    if (!listQuery.exec()) {
        setLastError(QStringLiteral("读取历史数据失败：%1")
                         .arg(listQuery.lastError().text()));
        emit samplesChanged();
        updateChartStatistics();
        return;
    }

    while (listQuery.next()) {
        QVariantMap sample;
        sample.insert(QStringLiteral("id"), listQuery.value(0));
        sample.insert(QStringLiteral("protocol"), listQuery.value(1));
        sample.insert(QStringLiteral("temperature"), listQuery.value(2));
        sample.insert(QStringLiteral("humidity"), listQuery.value(3));
        sample.insert(QStringLiteral("timestamp"), listQuery.value(4));
        m_recentSamples.append(sample);
    }

    if (!m_recentSamples.isEmpty()) {
        const QVariantMap newest = m_recentSamples.first().toMap();
        m_hasCurrentSample = true;
        m_latestProtocol = newest.value(QStringLiteral("protocol")).toString();
        m_latestTemperature = newest.value(QStringLiteral("temperature")).toDouble();
        m_latestHumidity = newest.value(QStringLiteral("humidity")).toDouble();
        m_latestTimestamp = newest.value(QStringLiteral("timestamp")).toString();
        emit currentSampleChanged();
    }

    emit samplesChanged();
    updateChartStatistics();
}

void TelemetryManager::loadRecentAlarms()
{
    m_recentAlarms.clear();
    if (!QSqlDatabase::contains(m_connectionName)) {
        emit alarmsChanged();
        return;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QStringLiteral(
        "SELECT id, severity, category, message, protocol, measured_value, "
        "threshold_value, recorded_at, acknowledged "
        "FROM alarm_events WHERE recorded_at >= ? "
        "ORDER BY id DESC LIMIT ?"));
    query.addBindValue(retentionCutoffText());
    query.addBindValue(maximumVisibleAlarms);

    if (!query.exec()) {
        setLastError(QStringLiteral("读取报警历史失败：%1")
                         .arg(query.lastError().text()));
        emit alarmsChanged();
        return;
    }

    while (query.next()) {
        QVariantMap alarm;
        alarm.insert(QStringLiteral("id"), query.value(0));
        alarm.insert(QStringLiteral("severity"), query.value(1));
        alarm.insert(QStringLiteral("category"), query.value(2));
        alarm.insert(QStringLiteral("message"), query.value(3));
        alarm.insert(QStringLiteral("protocol"), query.value(4));
        alarm.insert(QStringLiteral("measuredValue"), query.value(5));
        alarm.insert(QStringLiteral("thresholdValue"), query.value(6));
        alarm.insert(QStringLiteral("timestamp"), query.value(7));
        alarm.insert(QStringLiteral("acknowledged"), query.value(8).toInt() != 0);
        m_recentAlarms.append(alarm);
    }

    emit alarmsChanged();
}

void TelemetryManager::refreshStatistics()
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return;
    }

    QSqlDatabase database = QSqlDatabase::database(m_connectionName);
    const QString cutoff = retentionCutoffText();

    QSqlQuery sampleQuery(database);
    sampleQuery.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM telemetry_samples WHERE recorded_at >= ?"));
    sampleQuery.addBindValue(cutoff);
    if (sampleQuery.exec() && sampleQuery.next()) {
        m_totalSampleCount = sampleQuery.value(0).toInt();
    }

    QSqlQuery alarmQuery(database);
    alarmQuery.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM alarm_events "
        "WHERE acknowledged = 0 AND recorded_at >= ?"));
    alarmQuery.addBindValue(cutoff);
    if (alarmQuery.exec() && alarmQuery.next()) {
        m_activeAlarmCount = alarmQuery.value(0).toInt();
    }

    emit statisticsChanged();
}

void TelemetryManager::updateChartStatistics()
{
    const QVector<TelemetryChartModel::Sample> &samples = m_chartModel.samples();
    if (samples.isEmpty()) {
        m_temperatureMinimum = 0.0;
        m_temperatureMaximum = 0.0;
        m_temperatureAverage = 0.0;
        m_humidityMinimum = 0.0;
        m_humidityMaximum = 0.0;
        m_humidityAverage = 0.0;
        emit chartStatisticsChanged();
        return;
    }

    double temperatureMinimumValue = std::numeric_limits<double>::max();
    double temperatureMaximumValue = std::numeric_limits<double>::lowest();
    double humidityMinimumValue = std::numeric_limits<double>::max();
    double humidityMaximumValue = std::numeric_limits<double>::lowest();
    double temperatureTotal = 0.0;
    double humidityTotal = 0.0;

    for (const TelemetryChartModel::Sample &sample : samples) {
        temperatureMinimumValue = qMin(temperatureMinimumValue, sample.temperature);
        temperatureMaximumValue = qMax(temperatureMaximumValue, sample.temperature);
        humidityMinimumValue = qMin(humidityMinimumValue, sample.humidity);
        humidityMaximumValue = qMax(humidityMaximumValue, sample.humidity);
        temperatureTotal += sample.temperature;
        humidityTotal += sample.humidity;
    }

    m_temperatureMinimum = temperatureMinimumValue;
    m_temperatureMaximum = temperatureMaximumValue;
    m_temperatureAverage = temperatureTotal / samples.size();
    m_humidityMinimum = humidityMinimumValue;
    m_humidityMaximum = humidityMaximumValue;
    m_humidityAverage = humidityTotal / samples.size();
    emit chartStatisticsChanged();
}

void TelemetryManager::setLastError(const QString &message)
{
    if (m_lastError == message) {
        return;
    }

    m_lastError = message;
    emit lastErrorChanged();
}

bool TelemetryManager::saveSetting(const QString &key, const QString &value)
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return false;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QStringLiteral(
        "INSERT INTO monitor_settings(setting_key, setting_value) VALUES(?, ?) "
        "ON CONFLICT(setting_key) DO UPDATE SET setting_value = excluded.setting_value"));
    query.addBindValue(key);
    query.addBindValue(value);

    if (!query.exec()) {
        setLastError(QStringLiteral("保存监控设置失败：%1")
                         .arg(query.lastError().text()));
        return false;
    }
    return true;
}

QString TelemetryManager::readSetting(const QString &key,
                                      const QString &fallback) const
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return fallback;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QStringLiteral(
        "SELECT setting_value FROM monitor_settings WHERE setting_key = ?"));
    query.addBindValue(key);
    if (!query.exec() || !query.next()) {
        return fallback;
    }
    return query.value(0).toString();
}

void TelemetryManager::appendLiveSample(const QVariantMap &sample,
                                        qint64 timestampMs,
                                        const QString &protocol,
                                        double temperature,
                                        double humidity)
{
    m_recentSamples.prepend(sample);
    while (m_recentSamples.size() > maximumLiveSamples) {
        m_recentSamples.removeLast();
    }

    TelemetryChartModel::Sample chartSample;
    chartSample.timestampMs = timestampMs;
    chartSample.protocol = protocol;
    chartSample.temperature = temperature;
    chartSample.humidity = humidity;
    m_chartModel.appendSample(chartSample);
    m_chartModel.pruneBefore(timestampMs - retainedMilliseconds);

    emit samplesChanged();
    updateChartStatistics();
}

void TelemetryManager::evaluateAlarms(const QString &protocol,
                                      double temperature,
                                      double humidity,
                                      const QString &timestamp)
{
    if (temperature >= m_temperatureHighThreshold && !m_temperatureAlarmActive) {
        m_temperatureAlarmActive = true;
        createAlarm(QStringLiteral("HIGH"),
                    QStringLiteral("TEMPERATURE_HIGH"),
                    QStringLiteral("温度 %1 °C 超过上限 %2 °C")
                        .arg(temperature, 0, 'f', 1)
                        .arg(m_temperatureHighThreshold, 0, 'f', 1),
                    protocol,
                    temperature,
                    m_temperatureHighThreshold,
                    timestamp);
    } else if (temperature <= m_temperatureHighThreshold - temperatureHysteresis) {
        m_temperatureAlarmActive = false;
    }

    if (humidity >= m_humidityHighThreshold && !m_humidityAlarmActive) {
        m_humidityAlarmActive = true;
        createAlarm(QStringLiteral("MEDIUM"),
                    QStringLiteral("HUMIDITY_HIGH"),
                    QStringLiteral("湿度 %1 %RH 超过上限 %2 %RH")
                        .arg(humidity, 0, 'f', 1)
                        .arg(m_humidityHighThreshold, 0, 'f', 1),
                    protocol,
                    humidity,
                    m_humidityHighThreshold,
                    timestamp);
    } else if (humidity <= m_humidityHighThreshold - humidityHysteresis) {
        m_humidityAlarmActive = false;
    }
}

bool TelemetryManager::createAlarm(const QString &severity,
                                   const QString &category,
                                   const QString &message,
                                   const QString &protocol,
                                   double measuredValue,
                                   double thresholdValue,
                                   const QString &timestamp)
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return false;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QStringLiteral(
        "INSERT INTO alarm_events(severity, category, message, protocol, "
        "measured_value, threshold_value, recorded_at, acknowledged) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, 0)"));
    query.addBindValue(severity);
    query.addBindValue(category);
    query.addBindValue(message);
    query.addBindValue(protocol);
    query.addBindValue(measuredValue);
    query.addBindValue(thresholdValue);
    query.addBindValue(timestamp);

    if (!query.exec()) {
        setLastError(QStringLiteral("写入报警失败：%1").arg(query.lastError().text()));
        return false;
    }

    QVariantMap alarm;
    alarm.insert(QStringLiteral("id"), query.lastInsertId());
    alarm.insert(QStringLiteral("severity"), severity);
    alarm.insert(QStringLiteral("category"), category);
    alarm.insert(QStringLiteral("message"), message);
    alarm.insert(QStringLiteral("protocol"), protocol);
    alarm.insert(QStringLiteral("measuredValue"), measuredValue);
    alarm.insert(QStringLiteral("thresholdValue"), thresholdValue);
    alarm.insert(QStringLiteral("timestamp"), timestamp);
    alarm.insert(QStringLiteral("acknowledged"), false);
    m_recentAlarms.prepend(alarm);
    while (m_recentAlarms.size() > maximumVisibleAlarms) {
        m_recentAlarms.removeLast();
    }

    ++m_activeAlarmCount;
    emit alarmsChanged();
    emit statisticsChanged();
    emit alarmRaised(message);
    return true;
}

void TelemetryManager::pruneDatabase()
{
    const qint64 cutoffMs = retentionCutoffMs();
    const QString cutoff = QDateTime::fromMSecsSinceEpoch(cutoffMs)
                               .toString(timestampFormat);

    m_chartModel.pruneBefore(cutoffMs);
    updateChartStatistics();

    bool samplesPruned = false;
    for (qsizetype index = m_recentSamples.size() - 1; index >= 0; --index) {
        const QVariantMap sample = m_recentSamples.at(index).toMap();
        if (sample.value(QStringLiteral("timestamp")).toString() < cutoff) {
            m_recentSamples.removeAt(index);
            samplesPruned = true;
        }
    }
    if (samplesPruned) {
        emit samplesChanged();
    }

    bool alarmsPruned = false;
    for (qsizetype index = m_recentAlarms.size() - 1; index >= 0; --index) {
        const QVariantMap alarm = m_recentAlarms.at(index).toMap();
        if (alarm.value(QStringLiteral("timestamp")).toString() < cutoff) {
            m_recentAlarms.removeAt(index);
            alarmsPruned = true;
        }
    }
    if (alarmsPruned) {
        emit alarmsChanged();
    }

    if (m_hasCurrentSample && m_latestTimestamp < cutoff) {
        m_hasCurrentSample = false;
        m_latestProtocol.clear();
        m_latestTimestamp.clear();
        emit currentSampleChanged();
    }

    if (!QSqlDatabase::contains(m_connectionName)) {
        return;
    }

    QSqlDatabase database = QSqlDatabase::database(m_connectionName);

    if (!database.transaction()) {
        setLastError(QStringLiteral("启动数据库清理事务失败：%1")
                         .arg(database.lastError().text()));
        return;
    }

    QSqlQuery sampleQuery(database);
    sampleQuery.prepare(QStringLiteral(
        "DELETE FROM telemetry_samples WHERE recorded_at < ?"));
    sampleQuery.addBindValue(cutoff);

    QSqlQuery alarmQuery(database);
    alarmQuery.prepare(QStringLiteral(
        "DELETE FROM alarm_events WHERE recorded_at < ?"));
    alarmQuery.addBindValue(cutoff);

    if (!sampleQuery.exec() || !alarmQuery.exec()) {
        database.rollback();
        const QString errorText = !sampleQuery.lastError().text().isEmpty()
                                      ? sampleQuery.lastError().text()
                                      : alarmQuery.lastError().text();
        setLastError(QStringLiteral("清理一小时前数据失败：%1").arg(errorText));
        return;
    }

    if (!database.commit()) {
        setLastError(QStringLiteral("提交数据库清理事务失败：%1")
                         .arg(database.lastError().text()));
        return;
    }

    QSqlQuery optimize(database);
    optimize.exec(QStringLiteral("PRAGMA optimize"));
    refreshStatistics();
}

QString TelemetryManager::retentionCutoffText() const
{
    return QDateTime::currentDateTime()
        .addMSecs(-retainedMilliseconds)
        .toString(timestampFormat);
}

qint64 TelemetryManager::retentionCutoffMs() const
{
    return QDateTime::currentMSecsSinceEpoch() - retainedMilliseconds;
}
