#pragma once

#include <QAbstractTableModel>
#include <QString>
#include <QVector>

class TelemetryChartModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        TimestampColumn = 0,
        TemperatureColumn,
        HumidityColumn,
        ColumnCount
    };

    struct Sample {
        qint64 timestampMs = 0;
        double temperature = 0.0;
        double humidity = 0.0;
        QString protocol;
    };

    explicit TelemetryChartModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index,
                                int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void replaceSamples(const QVector<Sample> &samples);
    void appendSample(const Sample &sample);
    void pruneBefore(qint64 minimumTimestampMs);
    void clear();

    [[nodiscard]] const QVector<Sample> &samples() const;

private:
    QVector<Sample> m_samples;
};
