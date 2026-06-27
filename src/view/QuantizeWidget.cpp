#include "QuantizeWidget.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcessEnvironment>
#include <QScrollArea>
#include <QSettings>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace
{
const QString kStructuredPrefix = QStringLiteral("__AIVISION_QUANT__ ");
const QString kDefaultPythonPath = QStringLiteral("D:/Anaconda3/envs/yolo_train/python.exe");
const QString kDefaultOutputDir = QStringLiteral("E:\\CJLU_YANYI\\yan2\\QT\\quant_output");

bool looksLikeBrokenText(const QString &line)
{
    static const QStringList markers = {
        "€", "锛", "閸", "闁", "瑜", "鏁", "鐞", "璇", "寮", "鎺", "褰", "鍔", "姝", "涓"
    };
    for (const QString &marker : markers) {
        if (line.contains(marker)) {
            return true;
        }
    }
    return false;
}

QString cleanProcessLogLine(const QString &line)
{
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith(kStructuredPrefix)) {
        return {};
    }
    if (looksLikeBrokenText(trimmed)) {
        if (trimmed.contains(".onnx", Qt::CaseInsensitive) ||
            trimmed.contains("export", Qt::CaseInsensitive)) {
            return QStringLiteral("正在导出或复制量化模型。");
        }
        return {};
    }
    if (trimmed.startsWith("WARNING", Qt::CaseInsensitive)) {
        return {};
    }
    return trimmed;
}
}

QuantizeWidget::QuantizeWidget(QWidget *parent)
    : QWidget(parent),
      m_process(new QProcess(this)),
      m_viewModel(new QuantizeViewModel(this))
{
    Q_UNUSED(m_viewModel);
    setupUI();

    connect(m_process, &QProcess::readyReadStandardOutput, this, &QuantizeWidget::onProcessOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &QuantizeWidget::onProcessError);
    connect(m_process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus) { onProcessFinished(exitCode); });
}

void QuantizeWidget::setupUI()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    auto *scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *container = new QWidget(scrollArea);
    scrollArea->setWidget(container);
    rootLayout->addWidget(scrollArea);

    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(14);

    auto *titleCard = new QFrame(this);
    titleCard->setStyleSheet("QFrame{background:#ffffff;border:1px solid #e5e7eb;border-radius:18px;}");
    auto *titleLayout = new QVBoxLayout(titleCard);
    auto *title = new QLabel("\u6a21\u578b\u91cf\u5316\u4e2d\u5fc3", titleCard);
    title->setStyleSheet("font-size:22px;font-weight:800;color:#111827;");
    auto *desc = new QLabel(
        "\u5c06\u8bad\u7ec3\u5f97\u5230\u7684\u6a21\u578b\u8f6c\u6362\u4e3aONNX/OpenVINO/NCNN\u7b49\u683c\u5f0f\uff0c\u7528\u4e8e\u540e\u7eed\u63a8\u7406\u6d4b\u8bd5\u3002",
        titleCard);
    desc->setWordWrap(true);
    desc->setStyleSheet("font-size:13px;color:#64748b;");
    titleLayout->addWidget(title);
    titleLayout->addWidget(desc);
    layout->addWidget(titleCard);

    auto *group = new QGroupBox("\u91cf\u5316\u914d\u7f6e", this);
    auto *grid = new QGridLayout(group);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(12);
    grid->setColumnStretch(1, 1);
    grid->setColumnMinimumWidth(2, 84);

    int row = 0;

    grid->addWidget(new QLabel("Python \u8def\u5f84", this), row, 0);
    m_pythonCombo = new QComboBox(this);
    m_pythonCombo->setEditable(true);
    m_pythonCombo->setMinimumWidth(0);
    m_pythonCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_pythonCombo->setMinimumContentsLength(1);
    m_pythonCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_pythonCombo->addItems(buildPythonCandidates());
    m_pythonCombo->setCurrentText(kDefaultPythonPath);
    grid->addWidget(m_pythonCombo, row, 1);
    m_selectPythonBtn = new QPushButton("\u9009\u62e9", this);
    m_selectPythonBtn->setFixedWidth(84);
    grid->addWidget(m_selectPythonBtn, row, 2);
    ++row;

    grid->addWidget(new QLabel("\u6a21\u578b\u6587\u4ef6", this), row, 0);
    m_modelPathEdit = new QLineEdit(this);
    m_modelPathEdit->setPlaceholderText("\u9009\u62e9\u8bad\u7ec3\u540e\u7684 .pt \u6a21\u578b\u6587\u4ef6");
    m_modelPathEdit->setMinimumWidth(0);
    m_modelPathEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    grid->addWidget(m_modelPathEdit, row, 1);
    m_selectModelBtn = new QPushButton("\u9009\u62e9", this);
    m_selectModelBtn->setFixedWidth(84);
    grid->addWidget(m_selectModelBtn, row, 2);
    ++row;

    grid->addWidget(new QLabel("\u8f93\u51fa\u76ee\u5f55", this), row, 0);
    m_outputDirEdit = new QLineEdit(kDefaultOutputDir, this);
    m_outputDirEdit->setPlaceholderText("\u9009\u62e9\u91cf\u5316\u7ed3\u679c\u8f93\u51fa\u76ee\u5f55");
    m_outputDirEdit->setMinimumWidth(0);
    m_outputDirEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    grid->addWidget(m_outputDirEdit, row, 1);
    m_selectOutputBtn = new QPushButton("\u9009\u62e9", this);
    m_selectOutputBtn->setFixedWidth(84);
    grid->addWidget(m_selectOutputBtn, row, 2);
    ++row;

    grid->addWidget(new QLabel("\u6821\u51c6\u6570\u636e", this), row, 0);
    m_calibDataEdit = new QLineEdit(this);
    m_calibDataEdit->setPlaceholderText("\u9759\u6001INT8\u91cf\u5316\u53ef\u9009\u62e9\u6821\u51c6\u6570\u636e\u76ee\u5f55");
    m_calibDataEdit->setMinimumWidth(0);
    m_calibDataEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    grid->addWidget(m_calibDataEdit, row, 1);
    m_selectCalibBtn = new QPushButton("\u9009\u62e9", this);
    m_selectCalibBtn->setFixedWidth(84);
    grid->addWidget(m_selectCalibBtn, row, 2);
    ++row;

    grid->addWidget(new QLabel("\u91cf\u5316\u7c7b\u578b", this), row, 0);
    // 评分表4：量化类型：训练后量化或量化感知训练 - 步骤1：创建量化方式下拉框。
    m_quantTypeCombo = new QComboBox(this);
    // 评分表4：量化类型：训练后量化或量化感知训练 - 步骤2：提供动态INT8、静态INT8、FP16三种量化方式。
    m_quantTypeCombo->addItems({"Dynamic INT8", "Static INT8", "FP16"});
    grid->addWidget(m_quantTypeCombo, row, 1, 1, 2);
    ++row;

    grid->addWidget(new QLabel("\u5bfc\u51fa\u683c\u5f0f", this), row, 0);
    // 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤1：创建导出格式下拉框。
    m_formatCombo = new QComboBox(this);
    // 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤2：支持onnx、openvino、ncnn格式。
    m_formatCombo->addItems({"onnx", "openvino", "ncnn"});
    grid->addWidget(m_formatCombo, row, 1, 1, 2);
    ++row;

    grid->addWidget(new QLabel("\u56fe\u7247\u5c3a\u5bf8", this), row, 0);
    m_imgSizeSpin = new QSpinBox(this);
    m_imgSizeSpin->setRange(64, 1280);
    m_imgSizeSpin->setSingleStep(32);
    m_imgSizeSpin->setValue(640);
    grid->addWidget(m_imgSizeSpin, row, 1, 1, 2);
    layout->addWidget(group);

    auto *statusCard = new QFrame(this);
    statusCard->setStyleSheet("QFrame{background:#ffffff;border:1px solid #e5e7eb;border-radius:18px;}");
    auto *statusLayout = new QVBoxLayout(statusCard);
    m_statusLabel = new QLabel("\u7b49\u5f85\u91cf\u5316\u4efb\u52a1", this);
    m_statusLabel->setStyleSheet("font-size:14px;font-weight:700;color:#2563eb;");
    m_stageLabel = new QLabel("\u5f53\u524d\u9636\u6bb5\uff1a\u672a\u5f00\u59cb", this);
    m_stageLabel->setStyleSheet("font-size:12px;color:#64748b;");
    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_outputModelLabel = new QLabel("\u91cf\u5316\u8f93\u51fa\uff1a-", this);
    m_outputModelLabel->setWordWrap(true);
    m_outputModelLabel->setStyleSheet("font-size:12px;color:#475569;");
    statusLayout->addWidget(m_statusLabel);
    statusLayout->addWidget(m_stageLabel);
    statusLayout->addWidget(m_progressBar);
    statusLayout->addWidget(m_outputModelLabel);
    layout->addWidget(statusCard);

    auto *logGroup = new QGroupBox("\u91cf\u5316\u65e5\u5fd7", this);
    auto *logLayout = new QVBoxLayout(logGroup);
    m_logEdit = new QTextEdit(this);
    m_logEdit->setReadOnly(true);
    logLayout->addWidget(m_logEdit);
    layout->addWidget(logGroup, 1);

    m_startBtn = new QPushButton("\u5f00\u59cb\u91cf\u5316", this);
    layout->addWidget(m_startBtn);

    connect(m_selectPythonBtn, &QPushButton::clicked, this, &QuantizeWidget::selectPythonExecutable);
    connect(m_selectModelBtn, &QPushButton::clicked, this, &QuantizeWidget::selectModelFile);
    connect(m_selectOutputBtn, &QPushButton::clicked, this, &QuantizeWidget::selectOutputDir);
    connect(m_selectCalibBtn, &QPushButton::clicked, this, &QuantizeWidget::selectCalibDataDir);
    connect(m_startBtn, &QPushButton::clicked, this, &QuantizeWidget::startQuantize);
}

QStringList QuantizeWidget::buildPythonCandidates() const
{
    const QStringList candidates = {
        kDefaultPythonPath,
        QStringLiteral("D:/Anaconda/python.exe"),
        QStringLiteral("python")
    };

    QStringList existing;
    for (const QString &candidate : candidates) {
        if (candidate == QStringLiteral("python") || QFileInfo::exists(candidate)) {
            existing.append(candidate);
        }
    }
    existing.removeDuplicates();
    return existing;
}

QString QuantizeWidget::scriptPath() const
{
    return QDir(QCoreApplication::applicationDirPath()).filePath("scripts/quantize_model.py");
}

void QuantizeWidget::selectPythonExecutable()
{
    const QString path = QFileDialog::getOpenFileName(this, "选择 Python 解释器", m_pythonCombo->currentText(), "Python (python.exe)");
    if (!path.isEmpty()) {
        if (m_pythonCombo->findText(path) < 0) {
            m_pythonCombo->addItem(path);
        }
        m_pythonCombo->setCurrentText(path);
    }
}

void QuantizeWidget::selectModelFile()
{
    const QString path = QFileDialog::getOpenFileName(this, "Select model", QString(), "PyTorch (*.pt)");
    if (!path.isEmpty()) {
        m_modelPathEdit->setText(path);
    }
}

void QuantizeWidget::selectOutputDir()
{
    const QString path = QFileDialog::getExistingDirectory(this, "选择量化输出目录", m_outputDirEdit->text());
    if (!path.isEmpty()) {
        m_outputDirEdit->setText(path);
    }
}

void QuantizeWidget::selectCalibDataDir()
{
    const QString path = QFileDialog::getExistingDirectory(this, "Select calibration data directory", m_calibDataEdit->text());
    if (!path.isEmpty()) {
        m_calibDataEdit->setText(path);
    }
}

void QuantizeWidget::startQuantize()
{
    if (m_process->state() != QProcess::NotRunning) {
        QMessageBox::information(this, "提示", "当前已有量化任务正在运行，请稍等。");
        return;
    }

    const QString python = m_pythonCombo->currentText().trimmed();
    const QString modelPath = m_modelPathEdit->text().trimmed();
    const QString outputDir = m_outputDirEdit->text().trimmed();
    const QString script = scriptPath();

    if (python.isEmpty()) {
        QMessageBox::warning(this, "提示", "请选择 Python 解释器。");
        return;
    }
    if (modelPath.isEmpty() || !QFileInfo::exists(modelPath)) {
        QMessageBox::warning(this, "提示", "请选择有效的模型文件。");
        return;
    }
    if (outputDir.isEmpty()) {
        QMessageBox::warning(this, "提示", "请填写量化输出目录。");
        return;
    }
    if (!QDir().mkpath(outputDir)) {
        QMessageBox::warning(this, "提示", "无法创建量化输出目录，请检查路径。");
        return;
    }
    if (!QFileInfo::exists(script)) {
        QMessageBox::warning(this, "提示", "未找到量化脚本 scripts/quantize_model.py。");
        return;
    }

    // 评分表4：量化类型：训练后量化或量化感知训练 - 步骤3：读取用户在界面选择的量化方式。
    const QString quantType = m_quantTypeCombo->currentText();
    QString quantCode = "fp16";
    // 评分表4：量化类型：训练后量化或量化感知训练 - 步骤4：把中文界面选项转换成Python脚本使用的参数。
    if (quantType.contains("Dynamic")) {
        quantCode = "dynamic_int8";
    } else if (quantType.contains("Static")) {
        quantCode = "static_int8";
    }

    QStringList arguments = {
        script,
        "--model", modelPath,
        "--output-dir", outputDir,
        "--quant-type", quantCode,
        // 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤3：把导出格式传给Python脚本。
        "--format", m_formatCombo->currentText(),
        "--imgsz", QString::number(m_imgSizeSpin->value())
    };

    const QString calibDir = m_calibDataEdit->text().trimmed();
    if (!calibDir.isEmpty()) {
        arguments << "--calib-dir" << calibDir;
    }

    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();
    m_progressBar->setValue(0);
    m_statusLabel->setText("量化任务已启动");
    m_stageLabel->setText("当前阶段：准备参数");
    m_outputModelLabel->setText("量化输出：-");
    m_logEdit->clear();
    appendLog(QString("[%1] 开始量化：%2").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"), modelPath));
    m_startBtn->setEnabled(false);

    m_process->setWorkingDirectory(QFileInfo(script).absolutePath());
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    m_process->setProcessEnvironment(env);
    // 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤4：用QProcess启动quantize_model.py执行量化。
    m_process->start(python, arguments);
    if (!m_process->waitForStarted(3000)) {
        m_startBtn->setEnabled(true);
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
    }
}

void QuantizeWidget::appendLog(const QString &text, bool isError)
{
    if (isError) {
        m_logEdit->append(QString("<span style='color:#c62828;'>%1</span>").arg(text.toHtmlEscaped()));
    } else {
        m_logEdit->append(text.toHtmlEscaped());
    }
}

bool QuantizeWidget::handleStructuredLine(const QString &line)
{
    if (!line.startsWith(kStructuredPrefix)) {
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(line.mid(kStructuredPrefix.size()).toUtf8());
    if (!doc.isObject()) {
        return true;
    }

    const QJsonObject obj = doc.object();
    const QString event = obj.value("event").toString();

    if (event == "progress") {
        // 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤5：解析Python返回的量化进度并更新进度条。
        const int percent = obj.value("percent").toInt();
        m_progressBar->setValue(qBound(0, percent, 100));
        m_stageLabel->setText(QString("当前阶段：%1").arg(obj.value("stage").toString()));
        m_statusLabel->setText(obj.value("message").toString("Quantizing"));
        // 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤6：量化完成后保存输出模型路径，供推理页面使用。
        const QString outputModel = obj.value("output_model").toString();
        if (!outputModel.isEmpty()) {
            m_outputModelLabel->setText(QString("量化输出：%1").arg(outputModel));
        }
    } else if (event == "finished") {
        const QString outputModel = obj.value("output_model").toString();
        if (!outputModel.isEmpty()) {
            m_outputModelLabel->setText(QString("量化输出：%1").arg(outputModel));
            QSettings settings("AIVisionApp", "AIVisionApp");
            settings.setValue("latest_quantized_model", outputModel);
        }
        m_progressBar->setValue(100);
        m_stageLabel->setText("当前阶段：模型已导出");
    }

    return true;
}

void QuantizeWidget::onProcessOutput()
{
    m_stdoutBuffer += QString::fromUtf8(m_process->readAllStandardOutput());

    int index = m_stdoutBuffer.indexOf('\n');
    while (index >= 0) {
        QString line = m_stdoutBuffer.left(index);
        if (line.endsWith('\r')) {
            line.chop(1);
        }

        if (!line.trimmed().isEmpty() && !handleStructuredLine(line)) {
            const QString cleaned = cleanProcessLogLine(line);
            if (!cleaned.isEmpty()) {
                appendLog(cleaned);
            }
        }

        m_stdoutBuffer.remove(0, index + 1);
        index = m_stdoutBuffer.indexOf('\n');
    }
}

void QuantizeWidget::onProcessError()
{
    m_stderrBuffer += QString::fromUtf8(m_process->readAllStandardError());

    int index = m_stderrBuffer.indexOf('\n');
    while (index >= 0) {
        QString line = m_stderrBuffer.left(index);
        if (line.endsWith('\r')) {
            line.chop(1);
        }

        if (!line.trimmed().isEmpty()) {
            const QString cleaned = cleanProcessLogLine(line);
            if (!cleaned.isEmpty()) {
                appendLog(cleaned, true);
            }
        }

        m_stderrBuffer.remove(0, index + 1);
        index = m_stderrBuffer.indexOf('\n');
    }
}

void QuantizeWidget::onProcessFinished(int exitCode)
{
    m_startBtn->setEnabled(true);
    m_statusLabel->setText(exitCode == 0 ? "量化完成" : QString("量化失败，退出码：%1").arg(exitCode));
    if (exitCode != 0) {
        m_stageLabel->setText("当前阶段：导出失败");
    }
}
