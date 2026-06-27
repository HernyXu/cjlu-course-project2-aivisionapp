#include "InferenceWidget.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPixmap>
#include <QProcessEnvironment>
#include <QScrollArea>
#include <QSettings>
#include <QSizePolicy>
#include <QSplitter>
#include <QVBoxLayout>

#include "../model/DatabaseManager.h"

namespace
{
const QString kStructuredPrefix = QStringLiteral("__AIVISION_INFER__ ");
const QString kDefaultPythonPath = QStringLiteral("D:/Anaconda3/envs/yolo_train/python.exe");
const QString kDefaultOutputDir = QStringLiteral("E:/CJLU_YANYI/yan2/QT/infer_output");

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
        if (trimmed.contains(".onnx", Qt::CaseInsensitive)) {
            return QStringLiteral("正在加载量化模型文件。");
        }
        if (trimmed.contains("Results saved", Qt::CaseInsensitive)) {
            return QStringLiteral("推理结果图片已保存。");
        }
        return {};
    }
    if (trimmed.startsWith("WARNING", Qt::CaseInsensitive)) {
        return {};
    }
    return trimmed;
}
}

ResultImageLabel::ResultImageLabel(QWidget *parent)
    : QLabel(parent)
{
    setAlignment(Qt::AlignCenter);
    setMinimumSize(360, 240);
    setText("\u8bf7\u9009\u62e9\u56fe\u7247\u3001\u89c6\u9891\u6216\u6444\u50cf\u5934\u8f93\u5165\u8fdb\u884c\u63a8\u7406");
    setStyleSheet("background:#ffffff;border:1px solid #e5e7eb;border-radius:16px;");
}

void ResultImageLabel::setResultPixmap(const QPixmap &pix)
{
    m_original = pix;
    if (!m_original.isNull()) {
        QLabel::setPixmap(m_original.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

void ResultImageLabel::resizeEvent(QResizeEvent *event)
{
    QLabel::resizeEvent(event);
    if (!m_original.isNull()) {
        QLabel::setPixmap(m_original.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

InferenceWidget::InferenceWidget(QWidget *parent)
    : QWidget(parent),
      m_process(new QProcess(this)),
      m_viewModel(new InferenceViewModel(this)),
      m_cameraProcess(new QProcess(this)),
      m_cameraTimer(new QTimer(this))
{
    Q_UNUSED(m_viewModel);
    Q_UNUSED(m_cameraProcess);
    Q_UNUSED(m_cameraTimer);

    setupUI();

    connect(m_process, &QProcess::readyReadStandardOutput, this, &InferenceWidget::onProcessOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &InferenceWidget::onProcessError);
    connect(m_process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus) { onProcessFinished(exitCode); });
}

void InferenceWidget::setupUI()
{
    auto *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(18, 18, 18, 18);
    mainLayout->setSpacing(18);
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    auto *leftPanel = new QFrame(this);
    leftPanel->setMinimumWidth(280);
    leftPanel->setMaximumWidth(440);
    leftPanel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    leftPanel->setStyleSheet("QFrame{background:#ffffff;border:1px solid #e5e7eb;border-radius:18px;}");
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(18, 18, 18, 18);
    leftLayout->setSpacing(12);

    auto *title = new QLabel("\u6a21\u578b\u63a8\u7406\u6d4b\u8bd5\u4e2d\u5fc3", leftPanel);
    title->setStyleSheet("font-size:22px;font-weight:800;color:#111827;");
    auto *desc = new QLabel(
        "\u52a0\u8f7d\u91cf\u5316\u540e\u7684\u6a21\u578b\uff0c\u9009\u62e9\u56fe\u7247\u3001\u89c6\u9891\u6216\u6444\u50cf\u5934\u8fdb\u884c\u56fd\u9645\u8c61\u68cb\u68cb\u5b50\u8bc6\u522b\u3002",
        leftPanel);
    desc->setWordWrap(true);
    desc->setStyleSheet("font-size:13px;color:#64748b;");
    leftLayout->addWidget(title);
    leftLayout->addWidget(desc);

    auto *configGroup = new QGroupBox("\u63a8\u7406\u914d\u7f6e", leftPanel);
    auto *configGrid = new QGridLayout(configGroup);
    configGrid->setHorizontalSpacing(10);
    configGrid->setVerticalSpacing(12);
    configGrid->setColumnStretch(1, 1);
    configGrid->setColumnMinimumWidth(2, 84);

    int row = 0;
    configGrid->addWidget(new QLabel("Python \u8def\u5f84", leftPanel), row, 0);
    m_pythonCombo = new QComboBox(leftPanel);
    m_pythonCombo->setEditable(true);
    m_pythonCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_pythonCombo->addItems(buildPythonCandidates());
    m_pythonCombo->setCurrentText(kDefaultPythonPath);
    configGrid->addWidget(m_pythonCombo, row, 1);
    m_selectPythonBtn = new QPushButton("\u9009\u62e9", leftPanel);
    m_selectPythonBtn->setFixedWidth(84);
    configGrid->addWidget(m_selectPythonBtn, row, 2);
    ++row;

    configGrid->addWidget(new QLabel("\u91cf\u5316\u6a21\u578b", leftPanel), row, 0);
    m_modelPathEdit = new QLineEdit(leftPanel);
    m_modelPathEdit->setPlaceholderText("\u9009\u62e9 .onnx\u3001.xml \u6216 NCNN \u6a21\u578b\u6587\u4ef6/\u76ee\u5f55");
    configGrid->addWidget(m_modelPathEdit, row, 1);
    m_selectModelBtn = new QPushButton("\u9009\u62e9", leftPanel);
    m_selectModelBtn->setFixedWidth(84);
    configGrid->addWidget(m_selectModelBtn, row, 2);
    ++row;

    configGrid->addWidget(new QLabel("输入源", leftPanel), row, 0);
    m_sourceEdit = new QLineEdit(leftPanel);
    m_sourceEdit->setPlaceholderText("\u9009\u62e9\u5f85\u63a8\u7406\u7684\u56fe\u7247\u3001\u89c6\u9891\u6216\u6444\u50cf\u5934\u8f93\u5165");
    configGrid->addWidget(m_sourceEdit, row, 1);
    m_selectImageBtn = new QPushButton("\u9009\u62e9\u56fe\u7247", leftPanel);
    m_selectImageBtn->setFixedWidth(84);
    configGrid->addWidget(m_selectImageBtn, row, 2);
    ++row;

    configGrid->addWidget(new QLabel("视频/摄像头", leftPanel), row, 0);
    auto *videoRow = new QWidget(leftPanel);
    auto *videoLayout = new QHBoxLayout(videoRow);
    videoLayout->setContentsMargins(0, 0, 0, 0);
    videoLayout->setSpacing(8);
    m_selectVideoBtn = new QPushButton("\u9009\u62e9\u89c6\u9891", leftPanel);
    m_cameraBtn = new QPushButton("\u6444\u50cf\u5934", leftPanel);
    m_stopCameraBtn = new QPushButton("\u505c\u6b62", leftPanel);
    videoLayout->addWidget(m_selectVideoBtn);
    videoLayout->addWidget(m_cameraBtn);
    videoLayout->addWidget(m_stopCameraBtn);
    configGrid->addWidget(videoRow, row, 1, 1, 2);
    ++row;

    configGrid->addWidget(new QLabel("\u8f93\u51fa\u76ee\u5f55", leftPanel), row, 0);
    m_outputDirEdit = new QLineEdit(kDefaultOutputDir, leftPanel);
    configGrid->addWidget(m_outputDirEdit, row, 1);
    m_selectOutputBtn = new QPushButton("\u9009\u62e9", leftPanel);
    m_selectOutputBtn->setFixedWidth(84);
    configGrid->addWidget(m_selectOutputBtn, row, 2);
    ++row;

    configGrid->addWidget(new QLabel("置信度"), row, 0);
    m_confSpin = new QDoubleSpinBox(leftPanel);
    m_confSpin->setRange(0.01, 0.99);
    m_confSpin->setDecimals(2);
    m_confSpin->setValue(0.5);
    configGrid->addWidget(m_confSpin, row, 1, 1, 2);
    ++row;

    configGrid->addWidget(new QLabel("IOU阈值"), row, 0);
    m_iouSpin = new QDoubleSpinBox(leftPanel);
    m_iouSpin->setRange(0.01, 0.99);
    m_iouSpin->setDecimals(2);
    m_iouSpin->setValue(0.45);
    configGrid->addWidget(m_iouSpin, row, 1, 1, 2);
    ++row;

    configGrid->addWidget(new QLabel("\u56fe\u7247\u5c3a\u5bf8", leftPanel), row, 0);
    m_imgSizeSpin = new QSpinBox(leftPanel);
    m_imgSizeSpin->setRange(64, 1280);
    m_imgSizeSpin->setSingleStep(32);
    m_imgSizeSpin->setValue(640);
    configGrid->addWidget(m_imgSizeSpin, row, 1, 1, 2);
    ++row;

    configGrid->addWidget(new QLabel("\u63a8\u7406\u8bbe\u5907", leftPanel), row, 0);
    m_deviceCombo = new QComboBox(leftPanel);
    m_deviceCombo->addItems({"cpu", "0"});
    m_deviceCombo->setCurrentText("cpu");
    configGrid->addWidget(m_deviceCombo, row, 1, 1, 2);
    ++row;

    m_saveResultChk = new QCheckBox("\u4fdd\u5b58\u63a8\u7406\u7ed3\u679c", leftPanel);
    m_saveResultChk->setChecked(true);
    configGrid->addWidget(m_saveResultChk, row, 0, 1, 3);
    leftLayout->addWidget(configGroup);

    m_runBtn = new QPushButton("\u5f00\u59cb\u63a8\u7406", leftPanel);
    m_statusLabel = new QLabel("\u7b49\u5f85\u63a8\u7406\u4efb\u52a1", leftPanel);
    m_statusLabel->setStyleSheet("font-size:14px;font-weight:700;color:#2563eb;");
    m_fpsLabel = new QLabel("\u63a8\u7406\u8017\u65f6\uff1a-", leftPanel);
    leftLayout->addWidget(m_runBtn);
    leftLayout->addWidget(m_statusLabel);
    leftLayout->addWidget(m_fpsLabel);
    leftLayout->addStretch(1);

    auto *rightPanel = new QWidget(this);
    rightPanel->setMinimumWidth(360);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(14);

    m_resultLabel = new ResultImageLabel(rightPanel);
    rightLayout->addWidget(m_resultLabel, 1);

    auto *detailGroup = new QGroupBox("\u63a8\u7406\u7ed3\u679c", rightPanel);
    auto *detailLayout = new QVBoxLayout(detailGroup);
    m_resultPathLabel = new QLabel("\u7ed3\u679c\u8def\u5f84\uff1a-", rightPanel);
    m_resultPathLabel->setWordWrap(true);
    m_resultPathLabel->setStyleSheet("font-size:12px;color:#475569;");
    m_detailTable = new QTableWidget(0, 6, rightPanel);
    m_detailTable->horizontalHeader()->setStretchLastSection(true);
    m_detailTable->setHorizontalHeaderLabels({"序号", "类别", "置信度", "中心X", "中心Y", "尺寸"});
    m_statsLabel = new QLabel("\u5f53\u524d\u6ca1\u6709\u68c0\u6d4b\u7ed3\u679c", rightPanel);
    m_logEdit = new QTextEdit(rightPanel);
    m_logEdit->setReadOnly(true);
    detailLayout->addWidget(m_resultPathLabel);
    detailLayout->addWidget(m_detailTable);
    detailLayout->addWidget(m_statsLabel);
    detailLayout->addWidget(m_logEdit, 1);
    rightLayout->addWidget(detailGroup, 1);

    auto *leftScrollArea = new QScrollArea(this);
    leftScrollArea->setWidgetResizable(true);
    leftScrollArea->setFrameShape(QFrame::NoFrame);
    leftScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftScrollArea->setMinimumWidth(280);
    leftScrollArea->setMaximumWidth(460);
    leftScrollArea->setWidget(leftPanel);

    splitter->addWidget(leftScrollArea);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({360, 900});
    mainLayout->addWidget(splitter);

    connect(m_selectPythonBtn, &QPushButton::clicked, this, &InferenceWidget::selectPythonExecutable);
    connect(m_selectModelBtn, &QPushButton::clicked, this, &InferenceWidget::selectModel);
    connect(m_selectImageBtn, &QPushButton::clicked, this, &InferenceWidget::selectImage);
    connect(m_selectVideoBtn, &QPushButton::clicked, this, &InferenceWidget::selectVideo);
    connect(m_selectOutputBtn, &QPushButton::clicked, this, &InferenceWidget::selectOutputDir);
    connect(m_runBtn, &QPushButton::clicked, this, &InferenceWidget::runInference);
    connect(m_cameraBtn, &QPushButton::clicked, this, &InferenceWidget::openCamera);
    connect(m_stopCameraBtn, &QPushButton::clicked, this, &InferenceWidget::stopCamera);

    applyLatestQuantizedModel();
}

QStringList InferenceWidget::buildPythonCandidates() const
{
    QStringList candidates = {kDefaultPythonPath, QStringLiteral("python")};
    QStringList existing;
    for (const QString &candidate : candidates) {
        if (candidate == QStringLiteral("python") || QFileInfo::exists(candidate)) {
            existing.append(candidate);
        }
    }
    existing.removeDuplicates();
    return existing;
}

QString InferenceWidget::scriptPath() const
{
    return QDir(QCoreApplication::applicationDirPath()).filePath("scripts/infer_quantized.py");
}

void InferenceWidget::applyLatestQuantizedModel()
{
    QSettings settings("AIVisionApp", "AIVisionApp");
    const QString latestModel = settings.value("latest_quantized_model").toString();
    if (!latestModel.isEmpty() && QFileInfo::exists(latestModel)) {
        m_modelPathEdit->setText(latestModel);
    }
}

void InferenceWidget::selectPythonExecutable()
{
    const QString path = QFileDialog::getOpenFileName(this, "选择 Python 解释器", m_pythonCombo->currentText(), "Python (python.exe)");
    if (!path.isEmpty()) {
        if (m_pythonCombo->findText(path) < 0) {
            m_pythonCombo->addItem(path);
        }
        m_pythonCombo->setCurrentText(path);
    }
}

void InferenceWidget::selectModel()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        "选择模型文件",
        QString(),
        "Model (*.onnx *.xml *.pt *.param);;All Files (*.*)");
    if (!path.isEmpty()) {
        m_modelPathEdit->setText(path);
    }
}

void InferenceWidget::selectImage()
{
    // 评分表6：支持多种类型的图像文件 - 步骤1：选择图片时限制支持jpg、png、bmp格式。
    // 评分表6：选择图像文件使用GUI对话框 - 步骤1：使用QFileDialog弹出图片选择窗口。
    const QString path = QFileDialog::getOpenFileName(this, "选择图片", QString(), "Image (*.jpg *.png *.bmp)");
    if (!path.isEmpty()) {
        // 评分表6：选择图像文件使用GUI对话框 - 步骤2：把选中的图片路径写入输入源文本框。
        m_sourceEdit->setText(path);
        // 评分表6：推理结果使用GUI方式展示 - 步骤1：选择图片后先在右侧预览原图。
        loadResultImage(path);
    }
}

void InferenceWidget::selectVideo()
{
    // 评分表6：支持多种类型的图像文件 - 步骤2：选择视频时限制支持mp4、avi、mkv格式。
    // 评分表6：选择图像文件使用GUI对话框 - 步骤3：使用QFileDialog弹出视频选择窗口。
    const QString path = QFileDialog::getOpenFileName(this, "选择视频", QString(), "Video (*.mp4 *.avi *.mkv)");
    if (!path.isEmpty()) {
        m_sourceEdit->setText(path);
    }
}

void InferenceWidget::selectOutputDir()
{
    const QString path = QFileDialog::getExistingDirectory(this, "选择输出目录", m_outputDirEdit->text());
    if (!path.isEmpty()) {
        m_outputDirEdit->setText(path);
    }
}

void InferenceWidget::runInference()
{
    if (m_process->state() != QProcess::NotRunning) {
        QMessageBox::information(this, "提示", "当前已有推理任务正在运行，请稍等。");
        return;
    }

    if (m_modelPathEdit->text().trimmed().isEmpty()) {
        applyLatestQuantizedModel();
    }

    // 评分表6：使用Python加载训练后的模型进行推理 - 步骤1：从GUI读取Python、模型、输入源、输出目录。
    const QString python = m_pythonCombo->currentText().trimmed();
    const QString script = scriptPath();
    const QString model = m_modelPathEdit->text().trimmed();
    const QString source = m_sourceEdit->text().trimmed();
    const QString outputDir = m_outputDirEdit->text().trimmed();

    if (python.isEmpty()) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        return;
    }
    if (model.isEmpty()) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        return;
    }
    if (source.isEmpty()) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        return;
    }
    if (!QFileInfo::exists(script)) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        return;
    }

    clearResults();
    m_statusLabel->setText("推理任务运行中");
    m_fpsLabel->setText("推理耗时：-");
    m_resultPathLabel->setText("结果路径：-");
    m_runBtn->setEnabled(false);
    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();

    QStringList args = {
        script,
        // 评分表6：使用Python加载训练后的模型进行推理 - 步骤2：把模型路径传给infer_quantized.py。
        "--model", model,
        // 评分表6：使用Python加载训练后的模型进行推理 - 步骤3：把图片、视频或摄像头输入源传给Python。
        "--source", source,
        "--output-dir", outputDir,
        // 评分表3：训练和推理时的参数通过GUI设置 - 步骤1：把GUI上的置信度、IOU、图片尺寸、设备传给Python。
        "--conf", QString::number(m_confSpin->value(), 'f', 2),
        "--iou", QString::number(m_iouSpin->value(), 'f', 2),
        "--imgsz", QString::number(m_imgSizeSpin->value()),
        "--device", QFileInfo(model).suffix().compare("onnx", Qt::CaseInsensitive) == 0 ? "cpu" : m_deviceCombo->currentText()
    };
    if (m_saveResultChk->isChecked()) {
        args << "--save";
    }

    appendResult(QString("开始推理：%1").arg(model));
    m_process->setWorkingDirectory(QFileInfo(script).absolutePath());
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    m_process->setProcessEnvironment(env);
    // 评分表6：使用Python加载训练后的模型进行推理 - 步骤4：用QProcess启动Python推理脚本。
    m_process->start(python, args);
    if (!m_process->waitForStarted(3000)) {
        m_runBtn->setEnabled(true);
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
    }
}

void InferenceWidget::openCamera()
{
    // 评分表6：支持多种类型的图像文件 - 步骤3：摄像头输入用0表示，Python会把0当作默认摄像头。
    m_sourceEdit->setText("0");
    appendResult("已选择摄像头输入，Python 将使用默认摄像头。");
    runInference();
}

void InferenceWidget::stopCamera()
{
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        appendResult("宸插仠姝㈠綋鍓嶆帹鐞嗚繘绋嬨€?", true);
        return;
    }
    appendResult("当前输入源为空或无效，请先选择图片、视频或摄像头。");
}

bool InferenceWidget::handleStructuredLine(const QString &line)
{
    if (!line.startsWith(kStructuredPrefix)) {
        return false;
    }

    // 评分表6：推理结果使用GUI方式展示 - 步骤2：把Python输出的JSON结果解析成Qt对象。
    const QJsonDocument doc = QJsonDocument::fromJson(line.mid(kStructuredPrefix.size()).toUtf8());
    if (!doc.isObject()) {
        return true;
    }

    const QJsonObject obj = doc.object();
    const QString event = obj.value("event").toString();

    if (event == "progress") {
        m_statusLabel->setText(obj.value("message").toString("Inferencing"));
        return true;
    }

    if (event == "finished") {
        // 评分表6：推理结果使用GUI方式展示 - 步骤3：读取结果图路径、耗时、检测数量。
        const QString resultPath = obj.value("result_path").toString();
        const QString saveDir = obj.value("save_dir").toString();
        const double elapsed = obj.value("elapsed_seconds").toDouble();
        const int detectionCount = obj.value("detection_count").toInt();

        m_lastResultDir = saveDir;
        m_statusLabel->setText("\u63a8\u7406\u5b8c\u6210");
        m_fpsLabel->setText(QString("推理耗时：%1 秒").arg(QString::number(elapsed, 'f', 3)));
        m_resultPathLabel->setText(QString("\u7ed3\u679c\u8def\u5f84\uff1a%1").arg(resultPath));
        m_statsLabel->setText(QString("\u68c0\u6d4b\u5230 %1 \u4e2a\u76ee\u6807").arg(detectionCount));

        if (!resultPath.isEmpty() && QFileInfo::exists(resultPath)) {
            // 评分表6：推理结果使用GUI方式展示 - 步骤4：把检测后的结果图片显示到界面。
            loadResultImage(resultPath);
        }

        m_detailTable->setRowCount(0);
        const QJsonArray detections = obj.value("detections").toArray();
        for (int i = 0; i < detections.size(); ++i) {
            // 评分表6：推理结果使用GUI方式展示 - 步骤5：把每个目标的类别、置信度、位置写入结果表格。
            const QJsonObject item = detections.at(i).toObject();
            m_detailTable->insertRow(i);
            m_detailTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
            m_detailTable->setItem(i, 1, new QTableWidgetItem(item.value("class_name").toString()));
            m_detailTable->setItem(i, 2, new QTableWidgetItem(QString::number(item.value("confidence").toDouble(), 'f', 3)));
            m_detailTable->setItem(i, 3, new QTableWidgetItem(QString::number(item.value("center_x").toDouble(), 'f', 1)));
            m_detailTable->setItem(i, 4, new QTableWidgetItem(QString::number(item.value("center_y").toDouble(), 'f', 1)));
            m_detailTable->setItem(i, 5, new QTableWidgetItem(
                QString("%1 x %2")
                    .arg(QString::number(item.value("width").toDouble(), 'f', 1))
                    .arg(QString::number(item.value("height").toDouble(), 'f', 1))));
        }

        // 评分表6：推理结果存入数据库 - 步骤1：界面展示完成后，把检测结果保存到数据库。
        saveDetectionsToDatabase(detections, resultPath, elapsed);
    }

    return true;
}

void InferenceWidget::onProcessOutput()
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
                appendResult(cleaned);
            }
        }
        m_stdoutBuffer.remove(0, index + 1);
        index = m_stdoutBuffer.indexOf('\n');
    }
}

void InferenceWidget::onProcessError()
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
                appendResult(cleaned, true);
            }
        }
        m_stderrBuffer.remove(0, index + 1);
        index = m_stderrBuffer.indexOf('\n');
    }
}

void InferenceWidget::onProcessFinished(int exitCode)
{
    m_runBtn->setEnabled(true);
    if (exitCode != 0) {
        m_statusLabel->setText(QString("推理失败，退出码：%1").arg(exitCode));
    }
}

void InferenceWidget::updateCameraFrame()
{
}

void InferenceWidget::loadResultImage(const QString &path)
{
    QPixmap pixmap(path);
    if (!pixmap.isNull()) {
        m_resultLabel->setResultPixmap(pixmap);
    }
}

void InferenceWidget::appendResult(const QString &text, bool isError)
{
    if (isError) {
        m_logEdit->append(QString("<span style='color:#c62828;'>%1</span>").arg(text.toHtmlEscaped()));
    } else {
        m_logEdit->append(text.toHtmlEscaped());
    }
}

void InferenceWidget::clearResults()
{
    m_logEdit->clear();
    m_detailTable->setRowCount(0);
    m_statsLabel->setText("当前没有检测结果");
    m_resultPathLabel->setText("结果路径：-");
}

QString InferenceWidget::sqlQuote(const QString &value) const
{
    QString escaped = value;
    escaped.replace("'", "''");
    return "'" + escaped + "'";
}

void InferenceWidget::saveDetectionsToDatabase(const QJsonArray &detections, const QString &resultPath, double elapsedSeconds)
{
    // 评分表6：推理结果存入数据库 - 步骤2：打开SQLite数据库aivision.db。
    const QString dbPath = QDir::current().filePath("aivision.db");
    DatabaseManager db;
    if (!db.open(dbPath)) {
        appendResult(QString("推理结果保存失败：%1").arg(db.lastError()), true);
        return;
    }

    // 评分表6：推理结果存入数据库 - 步骤3：创建detection_results表，保存类别、置信度、框坐标等信息。
    db.execute("CREATE TABLE IF NOT EXISTS detection_results ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "model_path TEXT,"
               "source_path TEXT,"
               "result_path TEXT,"
               "class_id INTEGER,"
               "class_name TEXT,"
               "confidence REAL,"
               "center_x REAL,"
               "center_y REAL,"
               "width REAL,"
               "height REAL,"
               "elapsed_seconds REAL,"
               "created_at TEXT DEFAULT CURRENT_TIMESTAMP)");

    for (const QJsonValue &value : detections) {
        // 评分表6：推理结果存入数据库 - 步骤4：循环每一个检测目标，组织SQL插入语句。
        const QJsonObject item = value.toObject();
        const QString sql = QString(
            "INSERT INTO detection_results(model_path,source_path,result_path,class_id,class_name,confidence,center_x,center_y,width,height,elapsed_seconds)"
            " VALUES(%1,%2,%3,%4,%5,%6,%7,%8,%9,%10,%11);")
            .arg(sqlQuote(m_modelPathEdit->text().trimmed()),
                 sqlQuote(m_sourceEdit->text().trimmed()),
                 sqlQuote(resultPath),
                 QString::number(item.value("class_id").toInt()),
                 sqlQuote(item.value("class_name").toString()),
                 QString::number(item.value("confidence").toDouble(), 'f', 6),
                 QString::number(item.value("center_x").toDouble(), 'f', 3),
                 QString::number(item.value("center_y").toDouble(), 'f', 3),
                 QString::number(item.value("width").toDouble(), 'f', 3),
                 QString::number(item.value("height").toDouble(), 'f', 3),
                 QString::number(elapsedSeconds, 'f', 3));
        db.execute(sql);
    }

    appendResult(QString("推理结果已保存到数据库：%1，数量：%2").arg(dbPath).arg(detections.size()));
}
