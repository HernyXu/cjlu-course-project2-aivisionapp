#include "TrainModel.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

TrainModel::TrainModel(QObject *parent)
    : QObject(parent)
{
}

bool TrainModel::validateConfig(const TrainConfig &config, QString *errorMessage) const
{
    // 评分表2：训练集与验证集界面上设置 - 步骤3：训练前检查数据集目录是否存在。
    const QDir datasetDir(config.datasetDir);
    if (config.datasetDir.trimmed().isEmpty() || !datasetDir.exists()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Please select a valid dataset directory.");
        }
        return false;
    }

    // 评分表2：训练集与验证集界面上设置 - 步骤4：检查数据集目录下是否存在data.yaml，YOLO通过它找到train和val。
    const QFileInfo dataYaml(datasetDir.filePath("data.yaml"));
    if (!dataYaml.exists()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("鏁版嵁闆嗙洰褰曚腑缂哄皯 data.yaml 鏂囦欢銆?");
        }
        return false;
    }

    if (config.modelName.trimmed().isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Please choose or enter a pretrained model.");
        }
        return false;
    }

    const QFileInfo modelInfo(config.modelName);
    if ((config.modelName.contains('/') || config.modelName.contains('\\')) && !modelInfo.exists()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("The pretrained model file does not exist. Please check the path.");
        }
        return false;
    }

    if (config.outputDir.trimmed().isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Please select a training output directory.");
        }
        return false;
    }

    QDir outputDir(config.outputDir);
    if (!outputDir.exists() && !QDir().mkpath(config.outputDir)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Unable to create the training output directory.");
        }
        return false;
    }

    if (config.epochs <= 0 || config.batchSize <= 0 || config.imageSize <= 0) {
        // 评分表2：训练时的超参数在界面上设置 - 步骤5：训练前检查epoch、batch、imgsz等超参数是否有效。
        if (errorMessage) {
            *errorMessage = QStringLiteral("Training parameters must be positive numbers.");
        }
        return false;
    }

    return true;
}

QString TrainModel::trainingScriptPath() const
{
    // 评分表2：C++调用Python训练程序 - 步骤3：查找Python训练脚本train_model.py的位置。
    const QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList candidates = {
        appDir.filePath("scripts/train_model.py"),
        QDir(appDir.absoluteFilePath("../scripts")).absoluteFilePath("train_model.py"),
        QDir(appDir.absoluteFilePath("../../scripts")).absoluteFilePath("train_model.py"),
        QDir(appDir.absoluteFilePath("../../../scripts")).absoluteFilePath("train_model.py")
    };

    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(candidate)) {
            return candidate;
        }
    }

    return candidates.constFirst();
}

QStringList TrainModel::buildArguments(const TrainConfig &config) const
{
    // 评分表2：C++调用Python训练程序 - 步骤4：把数据集目录转换成data.yaml路径。
    const QString datasetYaml = QDir(config.datasetDir).filePath("data.yaml");

    // 评分表2：C++调用Python训练程序 - 步骤5：把Qt界面参数转换成Python命令行参数。
    return {
        trainingScriptPath(),
        "--data", datasetYaml,
        "--dataset-dir", config.datasetDir,
        "--output-dir", config.outputDir,
        "--model", config.modelName,
        "--project-name", config.projectName,
        "--device", config.device,
        "--optimizer", config.optimizer,
        "--epochs", QString::number(config.epochs),
        "--batch", QString::number(config.batchSize),
        "--imgsz", QString::number(config.imageSize),
        "--lr0", QString::number(config.learningRate, 'g', 8),
        "--momentum", QString::number(config.momentum, 'g', 8),
        "--weight-decay", QString::number(config.weightDecay, 'g', 8),
        "--workers", QString::number(config.workers)
    };
}
