#include "TrainViewModel.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace
{
const QString kStructuredPrefix = QStringLiteral("__AIVISION_PROGRESS__ ");
}

TrainViewModel::TrainViewModel(QObject *parent)
    : QObject(parent),
      m_process(new QProcess(this))
{
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    // 评分表2：实时显示训练过程信息 - 步骤2：连接Python标准输出信号，训练日志一输出就触发readStdOut。
    connect(m_process, &QProcess::readyReadStandardOutput, this, &TrainViewModel::readStdOut);
    // 评分表2：实时显示训练过程信息 - 步骤3：连接Python错误输出信号，报错信息也能显示到界面。
    connect(m_process, &QProcess::readyReadStandardError, this, &TrainViewModel::readStdErr);
    connect(m_process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            &TrainViewModel::handleFinished);
}

TrainViewModel::~TrainViewModel() = default;

bool TrainViewModel::startTraining(const TrainConfig &config, QString *errorMessage)
{
    if (isRunning()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Training task is already running.");
        }
        return false;
    }

    if (!m_model.validateConfig(config, errorMessage)) {
        return false;
    }

    const QFileInfo scriptInfo(m_model.trainingScriptPath());
    if (!scriptInfo.exists()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Training script scripts/train_model.py was not found.");
        }
        return false;
    }

    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();
    m_currentEpoch = 0;
    m_totalEpochs = config.epochs;

    if (epochChangedCallback) {
        epochChangedCallback(0, config.epochs);
    }
    if (statusChangedCallback) {
        statusChangedCallback(QStringLiteral("Training..."), false);
    }

    const QString program = config.pythonExecutable.trimmed().isEmpty()
        ? QStringLiteral("python")
        : config.pythonExecutable.trimmed();
    const QStringList arguments = m_model.buildArguments(config);

    if (logMessageCallback) {
        logMessageCallback(QStringLiteral("Start command: %1 %2").arg(program, arguments.join(' ')), false);
    }

    m_process->setWorkingDirectory(QFileInfo(scriptInfo.absolutePath()).absolutePath());
    // 评分表2：C++调用Python训练程序 - 步骤6：用QProcess启动Python解释器，并把训练参数传给train_model.py。
    m_process->start(program, arguments);
    if (!m_process->waitForStarted(3000)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Unable to start Python process. Please check Python path and dependencies.");
        }
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Start failed"), true);
        }
        return false;
    }

    return true;
}

void TrainViewModel::stopTraining()
{
    if (isRunning()) {
        m_process->kill();
    }
}

bool TrainViewModel::isRunning() const
{
    return m_process->state() != QProcess::NotRunning;
}

void TrainViewModel::readStdOut()
{
    // 评分表2：实时显示训练过程信息 - 步骤6：读取Python标准输出并交给appendLines逐行处理。
    appendLines(QString::fromUtf8(m_process->readAllStandardOutput()), false);
}

void TrainViewModel::readStdErr()
{
    // 评分表2：实时显示训练过程信息 - 步骤7：读取Python错误输出并交给appendLines逐行处理。
    appendLines(QString::fromUtf8(m_process->readAllStandardError()), true);
}

void TrainViewModel::handleFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (!m_stdoutBuffer.isEmpty()) {
        appendLines("\n", false);
    }
    if (!m_stderrBuffer.isEmpty()) {
        appendLines("\n", true);
    }

    QString summary;
    if (exitStatus == QProcess::CrashExit) {
        summary = QStringLiteral("Training process crashed.");
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Training crashed"), true);
        }
    } else if (exitCode == 0) {
        summary = QStringLiteral("Training finished. Please check best.pt and training logs in the output directory.");
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Training finished"), false);
        }
        if (epochChangedCallback) {
            epochChangedCallback(m_totalEpochs, m_totalEpochs);
        }
    } else {
        summary = QStringLiteral("Training failed, exit code: %1").arg(exitCode);
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Training failed"), true);
        }
    }

    if (trainingFinishedCallback) {
        trainingFinishedCallback(exitCode, summary);
    }
}

void TrainViewModel::appendLines(const QString &chunk, bool isError)
{
    QString &buffer = isError ? m_stderrBuffer : m_stdoutBuffer;
    buffer += chunk;

    int newLineIndex = buffer.indexOf('\n');
    while (newLineIndex >= 0) {
        QString line = buffer.left(newLineIndex);
        if (line.endsWith('\r')) {
            line.chop(1);
        }

        if (!line.trimmed().isEmpty()) {
            if (!isError) {
                // 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤3：优先解析Python输出的结构化JSON指标。
                if (handleStructuredLine(line)) {
                    buffer.remove(0, newLineIndex + 1);
                    newLineIndex = buffer.indexOf('\n');
                    continue;
                }
                parseProgressFromLine(line);
            }
            if (logMessageCallback) {
                logMessageCallback(line, isError);
            }
        }

        buffer.remove(0, newLineIndex + 1);
        newLineIndex = buffer.indexOf('\n');
    }
}

void TrainViewModel::parseProgressFromLine(const QString &line)
{
    static const QRegularExpression epochRegex(QStringLiteral("epoch\\s+(\\d+)\\s*/\\s*(\\d+)"),
                                               QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression compactRegex(QStringLiteral("\\b(\\d+)\\s*/\\s*(\\d+)\\b"));

    QRegularExpressionMatch match = epochRegex.match(line);
    if (!match.hasMatch()) {
        match = compactRegex.match(line);
    }

    if (!match.hasMatch()) {
        return;
    }

    bool okCurrent = false;
    bool okTotal = false;
    const int currentEpoch = match.captured(1).toInt(&okCurrent);
    const int totalEpochs = match.captured(2).toInt(&okTotal);
    if (!okCurrent || !okTotal || totalEpochs <= 0 || currentEpoch < 0 || currentEpoch > totalEpochs) {
        return;
    }

    m_currentEpoch = currentEpoch;
    m_totalEpochs = totalEpochs;
    if (epochChangedCallback) {
        epochChangedCallback(m_currentEpoch, m_totalEpochs);
    }
}

bool TrainViewModel::handleStructuredLine(const QString &line)
{
    if (!line.startsWith(kStructuredPrefix)) {
        return false;
    }

    // 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤4：把Python输出的JSON字符串转换成Qt可用的数据对象。
    const QByteArray payload = line.mid(kStructuredPrefix.size()).toUtf8();
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return true;
    }

    const QVariantMap map = document.object().toVariantMap();
    const QString event = map.value(QStringLiteral("event")).toString();

    if (event == QStringLiteral("epoch_end")) {
        const int epoch = map.value(QStringLiteral("epoch")).toInt();
        const int total = map.value(QStringLiteral("total_epochs")).toInt();
        if (epoch > 0 && total > 0) {
            m_currentEpoch = epoch;
            m_totalEpochs = total;
            if (epochChangedCallback) {
                epochChangedCallback(epoch, total);
            }
        }
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Training running"), false);
        }
    } else if (event == QStringLiteral("train_start")) {
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Training started"), false);
        }
    } else if (event == QStringLiteral("train_end")) {
        if (statusChangedCallback) {
            statusChangedCallback(QStringLiteral("Training finishing"), false);
        }
    }

    if (metricsUpdatedCallback) {
        // 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤5：把解析出的指标回传给TrainWidget刷新界面。
        metricsUpdatedCallback(map);
    }
    return true;
}
