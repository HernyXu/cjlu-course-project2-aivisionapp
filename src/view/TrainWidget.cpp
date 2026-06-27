#include "TrainWidget.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QSizePolicy>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QVBoxLayout>
#include <QPainter>
#include <QPainterPath>

#include "../model/DatabaseManager.h"

namespace
{
QString formatMetric(double value, int decimals = 4)
{
    return QString::number(value, 'f', decimals);
}
const QString kDefaultDatasetDir = QStringLiteral("E:/CJLU_YANYI/yan2/QT/ChessPieces");
const QString kDefaultOutputDir = QStringLiteral("E:/CJLU_YANYI/yan2/QT/train_output");
const QString kDefaultModelPath = QStringLiteral("E:/CJLU_YANYI/yan2/QT/yolov11m.pt");
const QString kDefaultPythonPath = QStringLiteral("D:/Anaconda3/envs/yolo_train/python.exe");

QStringList buildPythonCandidates()
{
    const QStringList candidates = {
        kDefaultPythonPath,
        QStringLiteral("D:/Anaconda/python.exe"),
        QStringLiteral("E:/dev/python/python3.10.4/python.exe"),
        QStringLiteral("C:/Users/85039/AppData/Local/Programs/Python/Python312/python.exe"),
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
}

TrainMetricChart::TrainMetricChart(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(160);
    setStyleSheet("background:#ffffff;border:1px solid #e5e7eb;border-radius:14px;");
}

void TrainMetricChart::setPoints(const QList<double> &values)
{
    m_values = values;
    update();
}

void TrainMetricChart::clear()
{
    m_values.clear();
    update();
}

void TrainMetricChart::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::white);
    painter.setPen(QColor("#111827"));
    painter.drawText(QRect(0, 10, width(), 24), Qt::AlignCenter, "mAP@50 训练曲线");

    const QRect chartRect(46, 42, qMax(20, width() - 70), qMax(20, height() - 68));
    painter.setPen(QColor("#cbd5e1"));
    painter.drawRect(chartRect);

    if (m_values.size() < 2) {
        painter.setPen(QColor("#94a3b8"));
        painter.drawText(chartRect, Qt::AlignCenter, "等待训练指标...");
        return;
    }

    QPainterPath path;
    for (int i = 0; i < m_values.size(); ++i) {
        // 评分表2：训练后的性能指标在界面上可视化 - 步骤4：把每一轮mAP@50换算成曲线图上的点。
        const double xRatio = double(i) / double(m_values.size() - 1);
        const double yRatio = qBound(0.0, m_values[i], 1.0);
        const QPointF point(chartRect.left() + xRatio * chartRect.width(),
                            chartRect.bottom() - yRatio * chartRect.height());
        if (i == 0) {
            path.moveTo(point);
        } else {
            path.lineTo(point);
        }
    }

    // 评分表2：训练后的性能指标在界面上可视化 - 步骤5：用QPainter把所有点连成mAP@50曲线。
    painter.setPen(QPen(QColor("#2563eb"), 3));
    painter.drawPath(path);
    painter.setPen(QColor("#475569"));
    painter.drawText(QRect(chartRect.left(), chartRect.bottom() + 4, chartRect.width(), 20),
                     Qt::AlignCenter,
                     QString("epochs: %1    latest: %2")
                         .arg(m_values.size())
                         .arg(QString::number(m_values.last(), 'f', 4)));
}

TrainWidget::TrainWidget(QWidget *parent)
    : QWidget(parent),
      m_viewModel(new TrainViewModel(this))
{
    setupUI();

    m_viewModel->logMessageCallback = [this](const QString &message, bool isError) {
        onLogMessage(message, isError);
    };
    m_viewModel->statusChangedCallback = [this](const QString &message, bool isError) {
        onStatusChanged(message, isError);
    };
    m_viewModel->epochChangedCallback = [this](int currentEpoch, int totalEpochs) {
        onEpochChanged(currentEpoch, totalEpochs);
    };
    m_viewModel->metricsUpdatedCallback = [this](const QVariantMap &metrics) {
        onMetricsUpdated(metrics);
    };
    m_viewModel->trainingFinishedCallback = [this](int exitCode, const QString &summary) {
        onTrainingFinished(exitCode, summary);
    };
}

void TrainWidget::setupUI()
{
    auto *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(18, 18, 18, 18);
    mainLayout->setSpacing(18);
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    auto *leftScrollArea = new QScrollArea(this);
    leftScrollArea->setWidgetResizable(true);
    leftScrollArea->setFrameShape(QFrame::NoFrame);
    leftScrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    leftScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftScrollArea->setMinimumWidth(320);
    leftScrollArea->setMaximumWidth(520);
    leftScrollArea->setStyleSheet("QScrollArea{background:transparent;border:none;}");

    auto *leftContainer = new QWidget(leftScrollArea);
    auto *leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(14);

    auto *headerCard = new QFrame(leftContainer);
    headerCard->setStyleSheet(
        "QFrame {"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #ffffff, stop:1 #eff6ff);"
        "  border: 1px solid #dbeafe;"
        "  border-radius: 18px;"
        "}"
    );
    auto *headerLayout = new QVBoxLayout(headerCard);
    headerLayout->setContentsMargins(18, 16, 18, 16);
    headerLayout->setSpacing(6);

    auto *titleLabel = new QLabel("模型训练中心", headerCard);
    titleLabel->setStyleSheet("font-size: 22px; font-weight: 800; color: #111827;");
    auto *descLabel = new QLabel(
        "配置数据集、模型、训练参数和Python环境，启动YOLO训练并实时查看日志与指标。",
        headerCard);
    descLabel->setWordWrap(true);
    descLabel->setStyleSheet("font-size: 13px; color: #64748b;");
    headerLayout->addWidget(titleLabel);
    headerLayout->addWidget(descLabel);
    leftLayout->addWidget(headerCard);

    auto *dataGroup = new QGroupBox("数据集与环境", leftContainer);
    auto *dataGrid = new QGridLayout(dataGroup);
    dataGrid->setHorizontalSpacing(10);
    dataGrid->setVerticalSpacing(12);
    dataGrid->setColumnStretch(1, 1);
    dataGrid->setColumnMinimumWidth(2, 84);

    dataGrid->addWidget(new QLabel("数据集目录"), 0, 0);
    m_datasetDirEdit = new QLineEdit(kDefaultDatasetDir, dataGroup);
    m_datasetDirEdit->setMinimumWidth(0);
    m_datasetDirEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_datasetDirEdit->setPlaceholderText("选择包含 data.yaml 的数据集目录");
    dataGrid->addWidget(m_datasetDirEdit, 0, 1);
    m_selectDatasetBtn = new QPushButton("选择", dataGroup);
    m_selectDatasetBtn->setFixedWidth(84);
    dataGrid->addWidget(m_selectDatasetBtn, 0, 2);

    dataGrid->addWidget(new QLabel("输出目录"), 1, 0);
    m_outputDirEdit = new QLineEdit(kDefaultOutputDir, dataGroup);
    m_outputDirEdit->setMinimumWidth(0);
    m_outputDirEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_outputDirEdit->setPlaceholderText("训练结果保存到这里");
    dataGrid->addWidget(m_outputDirEdit, 1, 1);
    m_selectOutputBtn = new QPushButton("选择", dataGroup);
    m_selectOutputBtn->setFixedWidth(84);
    dataGrid->addWidget(m_selectOutputBtn, 1, 2);

    dataGrid->addWidget(new QLabel("Python路径"), 2, 0);
    m_pythonCombo = new QComboBox(dataGroup);
    m_pythonCombo->setEditable(true);
    m_pythonCombo->setMinimumWidth(0);
    m_pythonCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_pythonCombo->setMinimumContentsLength(1);
    m_pythonCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_pythonCombo->addItems(buildPythonCandidates());
    m_pythonCombo->setCurrentText(kDefaultPythonPath);
    m_pythonCombo->setInsertPolicy(QComboBox::NoInsert);
    dataGrid->addWidget(m_pythonCombo, 2, 1);
    m_selectPythonBtn = new QPushButton("选择", dataGroup);
    m_selectPythonBtn->setFixedWidth(84);
    dataGrid->addWidget(m_selectPythonBtn, 2, 2);
    leftLayout->addWidget(dataGroup);

    auto *strategyGroup = new QGroupBox("训练策略", leftContainer);
    auto *strategyGrid = new QGridLayout(strategyGroup);
    strategyGrid->setHorizontalSpacing(10);
    strategyGrid->setVerticalSpacing(12);
    strategyGrid->setColumnStretch(1, 1);
    strategyGrid->setColumnMinimumWidth(2, 84);

    strategyGrid->addWidget(new QLabel("预训练模型"), 0, 0);
    m_modelEdit = new QLineEdit(kDefaultModelPath, strategyGroup);
    m_modelEdit->setMinimumWidth(0);
    m_modelEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_modelEdit->setPlaceholderText("选择 .pt 模型文件或输入模型名");
    strategyGrid->addWidget(m_modelEdit, 0, 1);
    m_selectModelBtn = new QPushButton("选择", strategyGroup);
    m_selectModelBtn->setFixedWidth(84);
    strategyGrid->addWidget(m_selectModelBtn, 0, 2);

    strategyGrid->addWidget(new QLabel("训练设备"), 1, 0);
    m_deviceCombo = new QComboBox(strategyGroup);
    m_deviceCombo->addItems({"cpu", "0", "0,1"});
    m_deviceCombo->setCurrentText("0");
    m_deviceCombo->setMinimumWidth(0);
    m_deviceCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_deviceCombo->setMinimumContentsLength(1);
    m_deviceCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    strategyGrid->addWidget(m_deviceCombo, 1, 1, 1, 2);

    strategyGrid->addWidget(new QLabel("优化器"), 2, 0);
    m_optimizerCombo = new QComboBox(strategyGroup);
    m_optimizerCombo->addItems({"auto", "SGD", "Adam", "AdamW"});
    m_optimizerCombo->setMinimumWidth(0);
    m_optimizerCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_optimizerCombo->setMinimumContentsLength(1);
    m_optimizerCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    strategyGrid->addWidget(m_optimizerCombo, 2, 1, 1, 2);

    strategyGrid->addWidget(new QLabel("项目名称"), 3, 0);
    m_projectNameEdit = new QLineEdit("chesspieces_yolov11m", strategyGroup);
    m_projectNameEdit->setMinimumWidth(0);
    m_projectNameEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_projectNameEdit->setPlaceholderText("Training project name");
    strategyGrid->addWidget(m_projectNameEdit, 3, 1, 1, 2);
    leftLayout->addWidget(strategyGroup);

    auto *hyperGroup = new QGroupBox("训练超参数", leftContainer);
    auto *hyperGrid = new QGridLayout(hyperGroup);
    hyperGrid->setHorizontalSpacing(10);
    hyperGrid->setVerticalSpacing(12);
    hyperGrid->setColumnStretch(1, 1);

    m_epochSpin = new QSpinBox(hyperGroup);
    m_epochSpin->setRange(1, 1000);
    m_epochSpin->setValue(100);
    hyperGrid->addWidget(new QLabel("训练轮数"), 0, 0);
    hyperGrid->addWidget(m_epochSpin, 0, 1);

    m_batchSpin = new QSpinBox(hyperGroup);
    m_batchSpin->setRange(1, 256);
    m_batchSpin->setValue(16);
    hyperGrid->addWidget(new QLabel("批大小"), 1, 0);
    hyperGrid->addWidget(m_batchSpin, 1, 1);

    m_imgSizeSpin = new QSpinBox(hyperGroup);
    m_imgSizeSpin->setRange(64, 1280);
    m_imgSizeSpin->setSingleStep(32);
    m_imgSizeSpin->setValue(640);
    hyperGrid->addWidget(new QLabel("图片尺寸"), 2, 0);
    hyperGrid->addWidget(m_imgSizeSpin, 2, 1);

    m_lrSpin = new QDoubleSpinBox(hyperGroup);
    m_lrSpin->setRange(0.000001, 1.0);
    m_lrSpin->setDecimals(6);
    m_lrSpin->setValue(0.01);
    hyperGrid->addWidget(new QLabel("学习率"), 3, 0);
    hyperGrid->addWidget(m_lrSpin, 3, 1);

    m_momentumSpin = new QDoubleSpinBox(hyperGroup);
    m_momentumSpin->setRange(0.0, 1.0);
    m_momentumSpin->setDecimals(4);
    m_momentumSpin->setValue(0.937);
    hyperGrid->addWidget(new QLabel("动量"), 4, 0);
    hyperGrid->addWidget(m_momentumSpin, 4, 1);

    m_weightDecaySpin = new QDoubleSpinBox(hyperGroup);
    m_weightDecaySpin->setRange(0.0, 1.0);
    m_weightDecaySpin->setDecimals(6);
    m_weightDecaySpin->setValue(0.0005);
    hyperGrid->addWidget(new QLabel("权重衰减"), 5, 0);
    hyperGrid->addWidget(m_weightDecaySpin, 5, 1);

    m_workersSpin = new QSpinBox(hyperGroup);
    m_workersSpin->setRange(0, 32);
    m_workersSpin->setValue(4);
    hyperGrid->addWidget(new QLabel("加载线程"), 6, 0);
    hyperGrid->addWidget(m_workersSpin, 6, 1);
    leftLayout->addWidget(hyperGroup);

    auto *buttonRow = new QHBoxLayout();
    m_startBtn = new QPushButton("开始训练", leftContainer);
    m_stopBtn = new QPushButton("停止训练", leftContainer);
    m_stopBtn->setEnabled(false);
    buttonRow->addWidget(m_startBtn);
    buttonRow->addWidget(m_stopBtn);
    leftLayout->addLayout(buttonRow);

    auto *configRow = new QHBoxLayout();
    m_saveConfigBtn = new QPushButton("保存配置", leftContainer);
    m_loadConfigBtn = new QPushButton("加载配置", leftContainer);
    configRow->addWidget(m_saveConfigBtn);
    configRow->addWidget(m_loadConfigBtn);
    leftLayout->addLayout(configRow);

    leftLayout->addStretch(1);
    leftScrollArea->setWidget(leftContainer);

    auto *rightScrollArea = new QScrollArea(this);
    rightScrollArea->setWidgetResizable(true);
    rightScrollArea->setFrameShape(QFrame::NoFrame);
    rightScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rightScrollArea->setStyleSheet("QScrollArea{background:transparent;border:none;}");

    auto *rightContainer = new QWidget(rightScrollArea);
    auto *rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(12);

    auto *statusCard = new QFrame(rightContainer);
    statusCard->setStyleSheet(
        "QFrame {"
        "  background: #ffffff;"
        "  border: 1px solid #e5e7eb;"
        "  border-radius: 18px;"
        "}"
    );
    auto *statusCardLayout = new QVBoxLayout(statusCard);
    statusCardLayout->setContentsMargins(16, 16, 16, 16);
    statusCardLayout->setSpacing(10);

    auto *statusRow = new QHBoxLayout();
    m_statusLabel = new QLabel("系统就绪", statusCard);
    m_statusLabel->setStyleSheet("font-size: 15px; font-weight: 700; color: #2563eb;");
    m_epochLabel = new QLabel("训练进度：0 / 0", statusCard);
    m_epochLabel->setStyleSheet("font-size: 13px; color: #475569;");
    m_clearLogBtn = new QPushButton("清空日志", statusCard);
    statusRow->addWidget(m_statusLabel);
    statusRow->addStretch(1);
    statusRow->addWidget(m_epochLabel);
    statusRow->addWidget(m_clearLogBtn);
    statusCardLayout->addLayout(statusRow);

    m_progressBar = new QProgressBar(statusCard);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    statusCardLayout->addWidget(m_progressBar);

    m_finishLabel = new QLabel("等待训练开始", statusCard);
    m_finishLabel->setStyleSheet("font-size: 13px; color: #64748b;");
    statusCardLayout->addWidget(m_finishLabel);

    m_stepLabel = new QLabel("当前阶段：未开始", statusCard);
    m_stepLabel->setStyleSheet("font-size: 12px; color: #64748b;");
    statusCardLayout->addWidget(m_stepLabel);

    auto *metricsFrame = new QFrame(statusCard);
    metricsFrame->setStyleSheet(
        "QFrame {"
        "  background: #f8fafc;"
        "  border: 1px solid #e2e8f0;"
        "  border-radius: 14px;"
        "}"
    );
    auto *metricsGrid = new QGridLayout(metricsFrame);
    metricsGrid->setContentsMargins(14, 14, 14, 14);
    metricsGrid->setHorizontalSpacing(12);
    metricsGrid->setVerticalSpacing(10);

    metricsGrid->addWidget(new QLabel("Box Loss"), 0, 0);
    m_boxLossValue = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_boxLossValue, 0, 1);

    metricsGrid->addWidget(new QLabel("Cls Loss"), 0, 2);
    m_clsLossValue = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_clsLossValue, 0, 3);

    metricsGrid->addWidget(new QLabel("DFL Loss"), 1, 0);
    m_dflLossValue = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_dflLossValue, 1, 1);

    metricsGrid->addWidget(new QLabel("Precision"), 1, 2);
    m_precisionValue = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_precisionValue, 1, 3);

    metricsGrid->addWidget(new QLabel("Recall"), 2, 0);
    m_recallValue = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_recallValue, 2, 1);

    metricsGrid->addWidget(new QLabel("mAP@50"), 2, 2);
    m_map50Value = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_map50Value, 2, 3);

    metricsGrid->addWidget(new QLabel("mAP@50-95"), 3, 0);
    m_map5095Value = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_map5095Value, 3, 1);

    metricsGrid->addWidget(new QLabel("学习率"), 3, 2);
    m_lrValue = createMetricValueLabel(metricsFrame);
    metricsGrid->addWidget(m_lrValue, 3, 3);

    metricsGrid->addWidget(new QLabel("输出目录"), 4, 0);
    m_saveDirValue = createMetricValueLabel(metricsFrame);
    m_saveDirValue->setWordWrap(true);
    metricsGrid->addWidget(m_saveDirValue, 4, 1, 1, 3);

    statusCardLayout->addWidget(metricsFrame);
    rightLayout->addWidget(statusCard);

    auto *logGroup = new QGroupBox("训练日志", rightContainer);
    auto *logLayout = new QVBoxLayout(logGroup);
    m_logEdit = new QTextEdit(logGroup);
    m_logEdit->setReadOnly(true);
    m_logEdit->setFont(QFont("Consolas", 10));
    logLayout->addWidget(m_logEdit);
    rightLayout->addWidget(logGroup, 1);

    auto *chartGroup = new QGroupBox("训练指标可视化", rightContainer);
    auto *chartLayout = new QVBoxLayout(chartGroup);
    m_metricChart = new TrainMetricChart(chartGroup);
    chartLayout->addWidget(m_metricChart);
    rightLayout->addWidget(chartGroup);

    auto *tipCard = new QFrame(rightContainer);
    tipCard->setStyleSheet(
        "QFrame {"
        "  background: #f8fafc;"
        "  border: 1px solid #e2e8f0;"
        "  border-radius: 16px;"
        "}"
    );
    auto *tipLayout = new QVBoxLayout(tipCard);
    tipLayout->setContentsMargins(16, 14, 16, 14);
    auto *tipLabel = new QLabel(
        "Before training, make sure Python has ultralytics installed and the dataset contains data.yaml. "
        "After training starts, logs, epoch progress and metrics will be shown here.",
        tipCard);
    tipLabel->setWordWrap(true);
    tipLabel->setStyleSheet("font-size: 12px; color: #64748b;");
    tipLayout->addWidget(tipLabel);
    rightLayout->addWidget(tipCard);

    rightScrollArea->setWidget(rightContainer);

    splitter->addWidget(leftScrollArea);
    splitter->addWidget(rightScrollArea);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({430, 900});
    mainLayout->addWidget(splitter);

    connect(m_selectDatasetBtn, &QPushButton::clicked, this, &TrainWidget::selectDatasetDir);
    connect(m_selectOutputBtn, &QPushButton::clicked, this, &TrainWidget::selectOutputDir);
    connect(m_selectPythonBtn, &QPushButton::clicked, this, &TrainWidget::selectPythonExecutable);
    connect(m_selectModelBtn, &QPushButton::clicked, this, &TrainWidget::selectModelFile);
    connect(m_startBtn, &QPushButton::clicked, this, &TrainWidget::startTraining);
    connect(m_stopBtn, &QPushButton::clicked, this, &TrainWidget::stopTraining);
    connect(m_saveConfigBtn, &QPushButton::clicked, this, &TrainWidget::saveConfig);
    connect(m_loadConfigBtn, &QPushButton::clicked, this, &TrainWidget::loadConfig);
    connect(m_clearLogBtn, &QPushButton::clicked, m_logEdit, &QTextEdit::clear);
}

TrainConfig TrainWidget::currentConfig() const
{
    TrainConfig config;
    config.pythonExecutable = m_pythonCombo->currentText().trimmed();
    // 评分表2：训练集与验证集界面上设置 - 步骤1：从界面读取数据集目录，目录里应包含data.yaml。
    config.datasetDir = m_datasetDirEdit->text().trimmed();
    config.outputDir = m_outputDirEdit->text().trimmed();
    config.modelName = m_modelEdit->text().trimmed();
    config.projectName = m_projectNameEdit->text().trimmed();
    config.device = m_deviceCombo->currentText();
    config.optimizer = m_optimizerCombo->currentText();
    // 评分表2：训练时的超参数在界面上设置 - 步骤1：从界面读取训练轮数epochs。
    config.epochs = m_epochSpin->value();
    // 评分表2：训练时的超参数在界面上设置 - 步骤2：从界面读取batch大小。
    config.batchSize = m_batchSpin->value();
    // 评分表2：训练时的超参数在界面上设置 - 步骤3：从界面读取输入图片尺寸imgsz。
    config.imageSize = m_imgSizeSpin->value();
    // 评分表2：训练时的超参数在界面上设置 - 步骤4：从界面读取学习率、动量、权重衰减等参数。
    config.learningRate = m_lrSpin->value();
    config.momentum = m_momentumSpin->value();
    config.weightDecay = m_weightDecaySpin->value();
    config.workers = m_workersSpin->value();
    return config;
}

void TrainWidget::setRunningState(bool running)
{
    m_startBtn->setEnabled(!running);
    m_stopBtn->setEnabled(running);
}

void TrainWidget::selectDatasetDir()
{
    // 评分表2：训练集与验证集界面上设置 - 步骤2：点击浏览按钮，用QFileDialog选择数据集根目录。
    const QString dir = QFileDialog::getExistingDirectory(this, "选择数据集目录", m_datasetDirEdit->text());
    if (!dir.isEmpty()) {
        m_datasetDirEdit->setText(dir);
    }
}

void TrainWidget::selectOutputDir()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "选择训练输出目录", m_outputDirEdit->text());
    if (!dir.isEmpty()) {
        m_outputDirEdit->setText(dir);
    }
}

void TrainWidget::selectPythonExecutable()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        "选择 Python 解释器",
        m_pythonCombo->currentText(),
        "Python executable (python.exe);;All files (*.*)");
    if (!path.isEmpty()) {
        if (m_pythonCombo->findText(path) < 0) {
            m_pythonCombo->addItem(path);
        }
        m_pythonCombo->setCurrentText(path);
    }
}

void TrainWidget::selectModelFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        "选择预训练模型",
        m_modelEdit->text(),
        "PyTorch 权重 (*.pt);;所有文件 (*.*)");
    if (!path.isEmpty()) {
        m_modelEdit->setText(path);
    }
}

void TrainWidget::startTraining()
{
    QString errorMessage;
    // 评分表2：C++调用Python训练程序 - 步骤1：点击开始训练后，先收集界面上的训练配置。
    const TrainConfig config = currentConfig();
    m_lastConfig = config;
    m_lastMetrics.clear();
    m_map50History.clear();
    if (m_metricChart) {
        // 评分表2：训练后的性能指标在界面上可视化 - 步骤1：训练开始前清空旧的指标曲线。
        m_metricChart->clear();
    }

    // 评分表2：实时显示训练过程信息 - 步骤1：训练开始前清空日志、重置进度条和指标显示。
    m_logEdit->clear();
    m_finishLabel->setText("训练尚未完成");
    m_progressBar->setRange(0, config.epochs);
    m_progressBar->setValue(0);
    m_epochLabel->setText(QString("训练进度：0 / %1").arg(config.epochs));
    m_stepLabel->setText("当前阶段：准备启动Python进程");
    updateMetricValue("box_loss", "--");
    updateMetricValue("cls_loss", "--");
    updateMetricValue("dfl_loss", "--");
    updateMetricValue("precision", "--");
    updateMetricValue("recall", "--");
    updateMetricValue("map50", "--");
    updateMetricValue("map5095", "--");
    updateMetricValue("lr", "--");
    updateMetricValue("save_dir", config.outputDir);
    m_logEdit->append(QString("[%1] 准备启动训练")
                          .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")));

    // 评分表2：C++调用Python训练程序 - 步骤2：调用ViewModel启动训练，底层会用QProcess运行Python脚本。
    if (!m_viewModel->startTraining(config, &errorMessage)) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        m_finishLabel->setText(errorMessage);
        return;
    }

    setRunningState(true);
}

void TrainWidget::stopTraining()
{
    m_viewModel->stopTraining();
    onLogMessage("Training is stopping, please wait...", true);
}

void TrainWidget::onLogMessage(const QString &message, bool isError)
{
    // 评分表2：实时显示训练过程信息 - 步骤4：Python输出的训练日志追加显示到日志框。
    const QString html = isError
        ? QString("<span style='color:#c62828;'>%1</span>").arg(message.toHtmlEscaped())
        : message.toHtmlEscaped();
    m_logEdit->append(html);
    m_logEdit->verticalScrollBar()->setValue(m_logEdit->verticalScrollBar()->maximum());
}

void TrainWidget::onStatusChanged(const QString &message, bool isError)
{
    m_statusLabel->setText(message);
    m_statusLabel->setStyleSheet(isError
        ? "font-size: 15px; font-weight: 700; color: #dc2626;"
        : "font-size: 15px; font-weight: 700; color: #2563eb;");
}

void TrainWidget::onEpochChanged(int currentEpoch, int totalEpochs)
{
    // 评分表2：实时显示训练过程信息 - 步骤5：根据当前epoch更新进度条和进度文字。
    const int safeTotal = qMax(totalEpochs, 1);
    m_progressBar->setRange(0, safeTotal);
    m_progressBar->setValue(qBound(0, currentEpoch, safeTotal));
    m_epochLabel->setText(QString("训练进度：%1 / %2").arg(currentEpoch).arg(totalEpochs));
}

void TrainWidget::onMetricsUpdated(const QVariantMap &metrics)
{
    // 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤1：接收Python传回来的训练指标。
    const QString event = metrics.value("event").toString();
    m_lastMetrics = metrics;
    if (event == "train_start") {
        m_stepLabel->setText("当前阶段：训练已启动，等待首轮指标");
        updateMetricValue("save_dir", metrics.value("save_dir").toString());
        return;
    }

    if (event == "epoch_end") {
        const int epoch = metrics.value("epoch").toInt();
        const int totalEpochs = metrics.value("total_epochs").toInt();
        m_stepLabel->setText(QString("Epoch %1 / %2 finished, validation metrics updated").arg(epoch).arg(totalEpochs));

        updateMetricValue("box_loss", formatMetric(metrics.value("box_loss").toDouble()));
        updateMetricValue("cls_loss", formatMetric(metrics.value("cls_loss").toDouble()));
        updateMetricValue("dfl_loss", formatMetric(metrics.value("dfl_loss").toDouble()));
        // 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤2：把precision、recall、mAP等指标显示到界面。
        updateMetricValue("precision", formatMetric(metrics.value("precision").toDouble()));
        updateMetricValue("recall", formatMetric(metrics.value("recall").toDouble()));
        updateMetricValue("map50", formatMetric(metrics.value("map50").toDouble()));
        updateMetricValue("map5095", formatMetric(metrics.value("map5095").toDouble()));
        updateMetricValue("lr", formatMetric(metrics.value("lr").toDouble(), 6));
        updateMetricValue("save_dir", metrics.value("save_dir").toString());
        // 评分表2：训练后的性能指标在界面上可视化 - 步骤2：把本轮mAP@50加入历史曲线数据。
        m_map50History.append(metrics.value("map50").toDouble());
        if (m_metricChart) {
            // 评分表2：训练后的性能指标在界面上可视化 - 步骤3：刷新mAP@50曲线图。
            m_metricChart->setPoints(m_map50History);
        }
        return;
    }

    if (event == "train_end") {
        m_stepLabel->setText("当前阶段：训练结束，正在整理最终结果");
        updateMetricValue("save_dir", metrics.value("save_dir").toString());
    }
}

void TrainWidget::onTrainingFinished(int exitCode, const QString &summary)
{
    setRunningState(false);
    m_finishLabel->setText(summary);
    if (exitCode == 0) {
        m_stepLabel->setText("当前阶段：训练已完成");
    }
    onLogMessage(summary, exitCode != 0);
    // 评分表2：保存训练结果到数据库 - 步骤1：训练结束后尝试保存训练记录。
    saveTrainingRecordToDatabase(exitCode, summary);
}

void TrainWidget::saveConfig()
{
    const QString path = QFileDialog::getSaveFileName(
        this,
        "保存训练配置",
        "train_config.json",
        "JSON (*.json)");
    if (path.isEmpty()) {
        return;
    }

    const TrainConfig config = currentConfig();
    QJsonObject object;
    object["python"] = config.pythonExecutable;
    object["dataset_dir"] = config.datasetDir;
    object["output_dir"] = config.outputDir;
    object["model"] = config.modelName;
    object["project_name"] = config.projectName;
    object["device"] = config.device;
    object["optimizer"] = config.optimizer;
    object["epochs"] = config.epochs;
    object["batch_size"] = config.batchSize;
    object["image_size"] = config.imageSize;
    object["learning_rate"] = config.learningRate;
    object["momentum"] = config.momentum;
    object["weight_decay"] = config.weightDecay;
    object["workers"] = config.workers;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        return;
    }

    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    file.close();
    onLogMessage(QString("配置已保存到：%1").arg(path), false);
}

void TrainWidget::loadConfig()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        "加载训练配置",
        QString(),
        "JSON (*.json)");
    if (path.isEmpty()) {
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
        return;
    }

    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    file.close();

    const QString pythonPath = object.value("python").toString(kDefaultPythonPath);
    if (m_pythonCombo->findText(pythonPath) < 0) {
        m_pythonCombo->addItem(pythonPath);
    }
    m_pythonCombo->setCurrentText(pythonPath);
    m_datasetDirEdit->setText(object.value("dataset_dir").toString(kDefaultDatasetDir));
    m_outputDirEdit->setText(object.value("output_dir").toString(kDefaultOutputDir));
    m_modelEdit->setText(object.value("model").toString(kDefaultModelPath));
    m_projectNameEdit->setText(object.value("project_name").toString("chesspieces_yolov11m"));

    const int deviceIndex = m_deviceCombo->findText(object.value("device").toString());
    if (deviceIndex >= 0) {
        m_deviceCombo->setCurrentIndex(deviceIndex);
    }

    const int optimizerIndex = m_optimizerCombo->findText(object.value("optimizer").toString());
    if (optimizerIndex >= 0) {
        m_optimizerCombo->setCurrentIndex(optimizerIndex);
    }

    m_epochSpin->setValue(object.value("epochs").toInt(100));
    m_batchSpin->setValue(object.value("batch_size").toInt(16));
    m_imgSizeSpin->setValue(object.value("image_size").toInt(640));
    m_lrSpin->setValue(object.value("learning_rate").toDouble(0.01));
    m_momentumSpin->setValue(object.value("momentum").toDouble(0.937));
    m_weightDecaySpin->setValue(object.value("weight_decay").toDouble(0.0005));
    m_workersSpin->setValue(object.value("workers").toInt(4));

    onLogMessage(QString("配置已加载：%1").arg(path), false);
}

QLabel *TrainWidget::createMetricValueLabel(QWidget *parent) const
{
    auto *label = new QLabel("--", parent);
    label->setStyleSheet("font-size: 13px; font-weight: 700; color: #0f172a;");
    return label;
}

void TrainWidget::updateMetricValue(const QString &key, const QString &value)
{
    if (m_metricLabels.isEmpty()) {
        m_metricLabels.insert("box_loss", m_boxLossValue);
        m_metricLabels.insert("cls_loss", m_clsLossValue);
        m_metricLabels.insert("dfl_loss", m_dflLossValue);
        m_metricLabels.insert("precision", m_precisionValue);
        m_metricLabels.insert("recall", m_recallValue);
        m_metricLabels.insert("map50", m_map50Value);
        m_metricLabels.insert("map5095", m_map5095Value);
        m_metricLabels.insert("lr", m_lrValue);
        m_metricLabels.insert("save_dir", m_saveDirValue);
    }

    if (m_metricLabels.contains(key) && m_metricLabels.value(key)) {
        m_metricLabels.value(key)->setText(value.isEmpty() ? "--" : value);
    }
}

QString TrainWidget::sqlQuote(const QString &value) const
{
    QString escaped = value;
    escaped.replace("'", "''");
    return "'" + escaped + "'";
}

void TrainWidget::saveTrainingRecordToDatabase(int exitCode, const QString &summary)
{
    Q_UNUSED(summary);

    if (exitCode != 0) {
        return;
    }

    // 评分表2：保存训练结果到数据库 - 步骤2：打开SQLite数据库aivision.db。
    const QString dbPath = QDir::current().filePath("aivision.db");
    DatabaseManager db;
    if (!db.open(dbPath)) {
        onLogMessage(QString("Failed to save training record: %1").arg(db.lastError()), true);
        return;
    }

    // 评分表2：保存训练结果到数据库 - 步骤3：创建train_records表，保存模型、数据集、epoch、batch、mAP、best.pt路径。
    db.execute("CREATE TABLE IF NOT EXISTS train_records ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "model_name TEXT,"
               "dataset_path TEXT,"
               "epochs INTEGER,"
               "batch_size INTEGER,"
               "map50 REAL,"
               "map95 REAL,"
               "best_model_path TEXT,"
               "train_time TEXT DEFAULT CURRENT_TIMESTAMP,"
               "summary TEXT)");

    QString saveDir = m_lastMetrics.value("save_dir").toString();
    if (saveDir.isEmpty()) {
        saveDir = m_lastConfig.outputDir;
    }
    QString bestModelPath = QDir(saveDir).filePath("weights/best.pt");
    if (!QFileInfo::exists(bestModelPath)) {
        bestModelPath = QDir(saveDir).filePath("best.pt");
    }

    const double map50 = m_lastMetrics.value("map50").toDouble();
    const double map95 = m_lastMetrics.value("map5095").toDouble();
    // 评分表2：保存训练结果到数据库 - 步骤4：组织INSERT语句，把本次训练结果写入train_records表。
    const QString sql = QString(
        "INSERT INTO train_records(model_name,dataset_path,epochs,batch_size,map50,map95,best_model_path)"
        " VALUES(%1,%2,%3,%4,%5,%6,%7);")
        .arg(sqlQuote(m_lastConfig.modelName),
             sqlQuote(m_lastConfig.datasetDir),
             QString::number(m_lastConfig.epochs),
             QString::number(m_lastConfig.batchSize),
             QString::number(map50, 'f', 6),
             QString::number(map95, 'f', 6),
             sqlQuote(bestModelPath));

    if (db.execute(sql)) {
        onLogMessage(QString("Training result saved to database: %1").arg(dbPath), false);
    } else {
        onLogMessage(QString("Failed to save training result: %1").arg(db.lastError()), true);
    }
}
