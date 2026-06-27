#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

struct TrainConfig
{
    QString pythonExecutable = "python";
    QString datasetDir;
    QString outputDir;
    QString modelName = "yolov12x.pt";
    QString projectName = "license_plate_det";
    QString device = "cpu";
    QString optimizer = "auto";
    int epochs = 100;
    int batchSize = 16;
    int imageSize = 640;
    double learningRate = 0.01;
    double momentum = 0.937;
    double weightDecay = 0.0005;
    int workers = 4;
};

class TrainModel : public QObject
{
public:
    explicit TrainModel(QObject *parent = nullptr);

    bool validateConfig(const TrainConfig &config, QString *errorMessage) const;
    QString trainingScriptPath() const;
    QStringList buildArguments(const TrainConfig &config) const;
};
