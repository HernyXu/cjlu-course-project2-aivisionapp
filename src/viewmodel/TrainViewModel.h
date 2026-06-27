#pragma once

#include <functional>
#include <QObject>
#include <QVariantMap>
#include <QProcess>
#include <QRegularExpression>

#include "../model/TrainModel.h"

class TrainViewModel : public QObject
{
public:
    explicit TrainViewModel(QObject *parent = nullptr);
    ~TrainViewModel() override;

    bool startTraining(const TrainConfig &config, QString *errorMessage);
    void stopTraining();
    bool isRunning() const;

    std::function<void(const QString &, bool)> logMessageCallback;
    std::function<void(const QString &, bool)> statusChangedCallback;
    std::function<void(int, int)> epochChangedCallback;
    std::function<void(const QVariantMap &)> metricsUpdatedCallback;
    std::function<void(int, const QString &)> trainingFinishedCallback;

private slots:
    void readStdOut();
    void readStdErr();
    void handleFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    void appendLines(const QString &chunk, bool isError);
    void parseProgressFromLine(const QString &line);
    bool handleStructuredLine(const QString &line);

    TrainModel m_model;
    QProcess *m_process = nullptr;
    QString m_stdoutBuffer;
    QString m_stderrBuffer;
    int m_currentEpoch = 0;
    int m_totalEpochs = 0;
};
