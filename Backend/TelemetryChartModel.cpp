#include "TelemetryChartModel.h"

TelemetryChartModel::TelemetryChartModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int TelemetryChartModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_samples.size();
}

int TelemetryChartModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant TelemetryChartModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_samples.size()) {
        return {};
    }

    const Sample &sample = m_samples.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case TimestampColumn:
            return static_cast<double>(sample.timestampMs);
        case TemperatureColumn:
            return sample.temperature;
        case HumidityColumn:
            return sample.humidity;
        default:
            return {};
        }
    }

    switch (role) {
    case Qt::UserRole + 1:
        return static_cast<double>(sample.timestampMs);
    case Qt::UserRole + 2:
        return sample.temperature;
    case Qt::UserRole + 3:
        return sample.humidity;
    case Qt::UserRole + 4:
        return sample.protocol;
    default:
        return {};
    }
}

QHash<int, QByteArray> TelemetryChartModel::roleNames() const
{
    return {
        {Qt::UserRole + 1, QByteArrayLiteral("timestampMs")},
        {Qt::UserRole + 2, QByteArrayLiteral("temperature")},
        {Qt::UserRole + 3, QByteArrayLiteral("humidity")},
        {Qt::UserRole + 4, QByteArrayLiteral("protocol")}
    };
}

void TelemetryChartModel::replaceSamples(const QVector<Sample> &samples)
{
    beginResetModel();
    m_samples = samples;
    endResetModel();
}

void TelemetryChartModel::appendSample(const Sample &sample)
{
    const int row = m_samples.size();
    beginInsertRows(QModelIndex(), row, row);
    m_samples.append(sample);
    endInsertRows();
}

void TelemetryChartModel::pruneBefore(qint64 minimumTimestampMs)
{
    int removeCount = 0;
    while (removeCount < m_samples.size()
           && m_samples.at(removeCount).timestampMs < minimumTimestampMs) {
        ++removeCount;
    }

    if (removeCount <= 0) {
        return;
    }

    beginRemoveRows(QModelIndex(), 0, removeCount - 1);
    m_samples.remove(0, removeCount);
    endRemoveRows();
}

void TelemetryChartModel::clear()
{
    if (m_samples.isEmpty()) {
        return;
    }

    beginResetModel();
    m_samples.clear();
    endResetModel();
}

const QVector<TelemetryChartModel::Sample> &TelemetryChartModel::samples() const
{
    return m_samples;
}
