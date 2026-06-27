#pragma once

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QList>
#include <QVariantMap>
#include <QPaintEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTextEdit>
#include <QWidget>

#include "../viewmodel/TrainViewModel.h"

class TrainMetricChart : public QWidget
{
public:
    explicit TrainMetricChart(QWidget *parent = nullptr);
    void setPoints(const QList<double> &values);
    void clear();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QList<double> m_values;
};

class TrainWidget : public QWidget
{
public:
    explicit TrainWidget(QWidget *parent = nullptr);

private slots:
    void selectDatasetDir();
    void selectOutputDir();
    void selectPythonExecutable();
    void selectModelFile();
    void startTraining();
    void stopTraining();
    void onLogMessage(const QString &message, bool isError);
    void onStatusChanged(const QString &message, bool isError);
    void onEpochChanged(int currentEpoch, int totalEpochs);
    void onMetricsUpdated(const QVariantMap &metrics);
    void onTrainingFinished(int exitCode, const QString &summary);
    void saveConfig();
    void loadConfig();

private:
    void setupUI();
    TrainConfig currentConfig() const;
    void setRunningState(bool running);
    QLabel *createMetricValueLabel(QWidget *parent) const;
    void updateMetricValue(const QString &key, const QString &value);
    void saveTrainingRecordToDatabase(int exitCode, const QString &summary);
    QString sqlQuote(const QString &value) const;

    QLineEdit *m_datasetDirEdit = nullptr;
    QPushButton *m_selectDatasetBtn = nullptr;
    QLineEdit *m_outputDirEdit = nullptr;
    QPushButton *m_selectOutputBtn = nullptr;
    QComboBox *m_pythonCombo = nullptr;
    QPushButton *m_selectPythonBtn = nullptr;
    QLineEdit *m_modelEdit = nullptr;
    QPushButton *m_selectModelBtn = nullptr;

    QSpinBox *m_epochSpin = nullptr;
    QSpinBox *m_batchSpin = nullptr;
    QSpinBox *m_imgSizeSpin = nullptr;
    QDoubleSpinBox *m_lrSpin = nullptr;
    QDoubleSpinBox *m_momentumSpin = nullptr;
    QDoubleSpinBox *m_weightDecaySpin = nullptr;
    QComboBox *m_deviceCombo = nullptr;
    QSpinBox *m_workersSpin = nullptr;
    QLineEdit *m_projectNameEdit = nullptr;
    QComboBox *m_optimizerCombo = nullptr;

    QTextEdit *m_logEdit = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_epochLabel = nullptr;
    QLabel *m_finishLabel = nullptr;
    QLabel *m_stepLabel = nullptr;
    QLabel *m_boxLossValue = nullptr;
    QLabel *m_clsLossValue = nullptr;
    QLabel *m_dflLossValue = nullptr;
    QLabel *m_precisionValue = nullptr;
    QLabel *m_recallValue = nullptr;
    QLabel *m_map50Value = nullptr;
    QLabel *m_map5095Value = nullptr;
    QLabel *m_lrValue = nullptr;
    QLabel *m_saveDirValue = nullptr;
    TrainMetricChart *m_metricChart = nullptr;

    QPushButton *m_startBtn = nullptr;
    QPushButton *m_stopBtn = nullptr;
    QPushButton *m_saveConfigBtn = nullptr;
    QPushButton *m_loadConfigBtn = nullptr;
    QPushButton *m_clearLogBtn = nullptr;

    TrainViewModel *m_viewModel = nullptr;
    QMap<QString, QLabel *> m_metricLabels;
    TrainConfig m_lastConfig;
    QVariantMap m_lastMetrics;
    QList<double> m_map50History;
};
