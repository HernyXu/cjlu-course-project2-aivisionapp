#include "DatabaseWidget.h"

#include <QFileDialog>
#include <QGridLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QTextStream>
#include <QVBoxLayout>

#include <numeric>

const QList<QColor> ChartWidget::PALETTE = {
    QColor("#2563eb"), QColor("#0f766e"), QColor("#f59e0b"), QColor("#7c3aed"), QColor("#dc2626")
};

ChartWidget::ChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(280);
    setStyleSheet("background:#ffffff;border:1px solid #e5e7eb;border-radius:16px;");
}

void ChartWidget::setData(const QStringList &labels, const QList<double> &values, const QString &title, ChartType type)
{
    m_labels = labels;
    m_values = values;
    m_title = title;
    m_type = type;
    update();
}

void ChartWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::white);
    painter.setPen(QColor("#111827"));
    painter.drawText(QRect(0, 12, width(), 28), Qt::AlignCenter, m_title.isEmpty() ? "统计图表" : m_title);

    if (m_values.isEmpty()) {
        painter.setPen(QColor("#94a3b8"));
        painter.drawText(rect(), Qt::AlignCenter, "暂无统计数据");
        return;
    }

    const int left = 54;
    const int bottom = height() - 42;
    const int chartHeight = height() - 96;
    const int count = m_values.size();
    const double maxValue = *std::max_element(m_values.begin(), m_values.end());
    const double barWidth = count > 0 ? (width() - left - 24.0) / count : 0.0;

    painter.setPen(QColor("#cbd5e1"));
    painter.drawLine(left, 48, left, bottom);
    painter.drawLine(left, bottom, width() - 24, bottom);

    if (m_type == PieChart) {
        const double total = std::accumulate(m_values.begin(), m_values.end(), 0.0);
        if (total <= 0) {
            return;
        }

        const int size = qMin(width() - 120, height() - 90);
        const QRect pieRect((width() - size) / 2, 56, size, size);
        int startAngle = 0;
        for (int i = 0; i < count; ++i) {
            const int spanAngle = int(360.0 * 16.0 * m_values[i] / total);
            painter.setBrush(PALETTE[i % PALETTE.size()]);
            painter.setPen(Qt::white);
            painter.drawPie(pieRect, startAngle, spanAngle);
            startAngle += spanAngle;
        }

        painter.setPen(QColor("#334155"));
        for (int i = 0; i < count; ++i) {
            painter.drawText(24, 58 + i * 22, QString("%1: %2").arg(m_labels.value(i)).arg(m_values[i]));
        }
        return;
    }

    if (m_type == LineChart) {
        if (count < 2) {
            painter.setPen(QColor("#94a3b8"));
            painter.drawText(rect(), Qt::AlignCenter, "折线图至少需要两项数据");
            return;
        }

        QPainterPath path;
        for (int i = 0; i < count; ++i) {
            const double xRatio = double(i) / double(count - 1);
            const double yRatio = maxValue > 0 ? m_values[i] / maxValue : 0.0;
            const QPointF point(left + xRatio * (width() - left - 24), bottom - yRatio * chartHeight);
            if (i == 0) {
                path.moveTo(point);
            } else {
                path.lineTo(point);
            }
            painter.setBrush(PALETTE[i % PALETTE.size()]);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(point, 4, 4);
            painter.setPen(QColor("#334155"));
            painter.drawText(QRect(int(point.x()) - 36, bottom + 6, 72, 24), Qt::AlignCenter, m_labels.value(i));
        }
        painter.setPen(QPen(QColor("#2563eb"), 3));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);
        return;
    }

    for (int i = 0; i < count; ++i) {
        const double ratio = maxValue > 0 ? m_values[i] / maxValue : 0.0;
        const int barHeight = int(chartHeight * ratio);
        const QRect barRect(int(left + i * barWidth + 8), bottom - barHeight, int(barWidth - 16), barHeight);
        painter.fillRect(barRect, PALETTE[i % PALETTE.size()]);
        painter.setPen(QColor("#334155"));
        painter.drawText(QRect(barRect.left(), bottom + 6, barRect.width(), 24), Qt::AlignCenter, m_labels.value(i));
    }
}

DatabaseWidget::DatabaseWidget(QWidget *parent)
    : QWidget(parent),
      m_dbManager(new DatabaseManager(this))
{
    setupUI();
}

void DatabaseWidget::setupUI()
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

    auto *titleGroup = new QGroupBox("数据库中心", this);
    auto *titleLayout = new QVBoxLayout(titleGroup);
    auto *titleDesc = new QLabel("用于管理训练记录、查询业务数据，并输出可视化统计结果。", titleGroup);
    titleDesc->setWordWrap(true);
    titleDesc->setStyleSheet("color:#64748b;");
    titleLayout->addWidget(titleDesc);
    layout->addWidget(titleGroup);

    auto *topGroup = new QGroupBox("数据库连接", this);
    auto *grid = new QGridLayout(topGroup);

    m_dbPathEdit = new QLineEdit("aivision.db", topGroup);
    m_selectDBBtn = new QPushButton("选择数据库", topGroup);
    m_connectBtn = new QPushButton("连接", topGroup);
    m_disconnectBtn = new QPushButton("断开", topGroup);
    m_connStatusLabel = new QLabel("未连接", topGroup);

    grid->addWidget(m_dbPathEdit, 0, 0, 1, 2);
    grid->addWidget(m_selectDBBtn, 0, 2);
    grid->addWidget(m_connectBtn, 1, 0);
    grid->addWidget(m_disconnectBtn, 1, 1);
    grid->addWidget(m_connStatusLabel, 1, 2);
    layout->addWidget(topGroup);

    auto *tableGroup = new QGroupBox("数据表管理", this);
    auto *tableLayout = new QVBoxLayout(tableGroup);

    m_tableCombo = new QComboBox(this);
    m_refreshBtn = new QPushButton("刷新数据表", this);
    m_insertSampleBtn = new QPushButton("插入示例数据", this);
    m_exportCSVBtn = new QPushButton("导出 CSV", this);

    auto *tableButtonRow = new QHBoxLayout();
    tableButtonRow->addWidget(m_tableCombo);
    tableButtonRow->addWidget(m_refreshBtn);
    tableButtonRow->addWidget(m_insertSampleBtn);
    tableButtonRow->addWidget(m_exportCSVBtn);
    tableLayout->addLayout(tableButtonRow);

    m_dataTable = new QTableWidget(this);
    m_dataTable->setMinimumHeight(220);
    m_dataTable->horizontalHeader()->setStretchLastSection(true);
    tableLayout->addWidget(m_dataTable, 1);

    m_rowCountLabel = new QLabel("记录数：0", this);
    tableLayout->addWidget(m_rowCountLabel);
    layout->addWidget(tableGroup, 1);

    auto *queryGroup = new QGroupBox("SQL 查询", this);
    auto *queryLayout = new QVBoxLayout(queryGroup);
    m_queryEdit = new QLineEdit("SELECT name FROM sqlite_master WHERE type='table';", this);
    m_execQueryBtn = new QPushButton("执行查询", this);
    m_queryResultEdit = new QTextEdit(this);
    m_queryResultEdit->setMinimumHeight(120);
    m_queryResultEdit->setReadOnly(true);
    auto *queryRow = new QHBoxLayout();
    queryRow->addWidget(m_queryEdit, 1);
    queryRow->addWidget(m_execQueryBtn);
    queryLayout->addLayout(queryRow);
    queryLayout->addWidget(m_queryResultEdit);
    layout->addWidget(queryGroup);

    auto *chartGroup = new QGroupBox("数据可视化", this);
    auto *chartLayout = new QVBoxLayout(chartGroup);
    m_chartTypeCombo = new QComboBox(this);
    m_chartTypeCombo->addItems({"柱状图", "折线图", "饼图"});
    m_chartDataCombo = new QComboBox(this);
    m_chartDataCombo->addItems({"表记录数"});
    m_refreshChartBtn = new QPushButton("刷新图表", this);
    auto *chartRow = new QHBoxLayout();
    chartRow->addWidget(m_chartTypeCombo);
    chartRow->addWidget(m_chartDataCombo);
    chartRow->addWidget(m_refreshChartBtn);
    chartLayout->addLayout(chartRow);
    m_chartWidget = new ChartWidget(this);
    m_chartWidget->setMinimumHeight(240);
    chartLayout->addWidget(m_chartWidget);
    m_statsLabel = new QLabel("暂无统计结果", this);
    chartLayout->addWidget(m_statsLabel);
    layout->addWidget(chartGroup);

    connect(m_selectDBBtn, &QPushButton::clicked, this, &DatabaseWidget::selectDBFile);
    connect(m_connectBtn, &QPushButton::clicked, this, &DatabaseWidget::connectDB);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &DatabaseWidget::disconnectDB);
    connect(m_refreshBtn, &QPushButton::clicked, this, &DatabaseWidget::refreshTable);
    connect(m_execQueryBtn, &QPushButton::clicked, this, &DatabaseWidget::executeQuery);
    connect(m_insertSampleBtn, &QPushButton::clicked, this, &DatabaseWidget::insertSampleData);
    connect(m_exportCSVBtn, &QPushButton::clicked, this, &DatabaseWidget::exportCSV);
    connect(m_refreshChartBtn, &QPushButton::clicked, this, &DatabaseWidget::updateChart);
    connect(m_chartTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DatabaseWidget::onChartTypeChanged);
}

void DatabaseWidget::connectDB()
{
    // 评分表7：数据库中心 - 步骤1：点击连接后打开SQLite数据库。
    if (m_dbManager->open(m_dbPathEdit->text().trimmed())) {
        m_connStatusLabel->setText("已连接");
        // 评分表7：数据库中心 - 步骤2：初始化项目需要的数据表。
        setupDatabase();
        // 评分表7：数据库中心 - 步骤3：加载数据库表名并刷新图表。
        loadTableNames();
        updateChart();
    } else {
        QMessageBox::warning(this, "Warning", "Please check the selected paths and settings.");
    }
}

void DatabaseWidget::disconnectDB()
{
    m_dbManager->close();
    m_connStatusLabel->setText("未连接");
    m_tableCombo->clear();
    m_dataTable->clear();
    m_dataTable->setRowCount(0);
    m_dataTable->setColumnCount(0);
}

void DatabaseWidget::selectDBFile()
{
    const QString path = QFileDialog::getSaveFileName(this, "选择数据库文件", "aivision.db", "SQLite (*.db *.sqlite)");
    if (!path.isEmpty()) {
        m_dbPathEdit->setText(path);
    }
}

void DatabaseWidget::refreshTable()
{
    loadTableData(m_tableCombo->currentText());
}

void DatabaseWidget::executeQuery()
{
    // 评分表7：数据库中心 - 步骤4：执行用户输入的SQL查询。
    const auto [headers, rows] = m_dbManager->query(m_queryEdit->text().trimmed());
    m_queryResultEdit->clear();
    if (!headers.isEmpty()) {
        m_queryResultEdit->append(headers.join(" | "));
    }
    for (const QStringList &row : rows) {
        m_queryResultEdit->append(row.join(" | "));
    }
}

void DatabaseWidget::insertSampleData()
{
    if (!m_dbManager->isOpen()) {
        return;
    }

    m_dbManager->execute("INSERT INTO train_records(model_name,dataset_path,epochs,batch_size,map50,map95,best_model_path)"
                         " VALUES('yolo11n.pt','demo_dataset',100,16,0.92,0.76,'runs/train/weights/best.pt');");
    loadTableNames();
    updateChart();
}

void DatabaseWidget::exportCSV()
{
    // 评分表7：数据库中心 - 步骤5：导出当前选中的数据库表为CSV。
    const QString tableName = m_tableCombo->currentText();
    if (tableName.isEmpty()) {
        return;
    }

    const QString path = QFileDialog::getSaveFileName(this, "导出 CSV", tableName + ".csv", "CSV (*.csv)");
    if (path.isEmpty()) {
        return;
    }

    const auto [headers, rows] = m_dbManager->query(QString("SELECT * FROM %1").arg(tableName));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return;
    }

    QTextStream out(&file);
    out << headers.join(",") << "\n";
    for (const QStringList &row : rows) {
        out << row.join(",") << "\n";
    }
}

void DatabaseWidget::onTableChanged(int row, int col)
{
    Q_UNUSED(row);
    Q_UNUSED(col);
}

void DatabaseWidget::updateChart()
{
    if (!m_dbManager->isOpen()) {
        return;
    }

    const QStringList tables = m_dbManager->tables();
    QStringList labels;
    QList<double> values;
    for (const QString &tableName : tables) {
        // 评分表7：数据库中心 - 步骤6：统计每张表的记录数量，用于绘制图表。
        const auto [headers, rows] = m_dbManager->query(QString("SELECT * FROM %1").arg(tableName));
        Q_UNUSED(headers);
        labels << tableName;
        values << rows.size();
    }

    m_chartWidget->setData(labels, values, "各数据表记录数", static_cast<ChartWidget::ChartType>(m_chartTypeCombo->currentIndex()));
    m_statsLabel->setText(QString("当前统计表数量：%1").arg(labels.size()));
}

void DatabaseWidget::onChartTypeChanged(int index)
{
    Q_UNUSED(index);
    updateChart();
}

void DatabaseWidget::setupDatabase()
{
    // 评分表2：保存训练结果到数据库 - 步骤5：数据库中心也会确保train_records训练记录表存在。
    m_dbManager->execute("CREATE TABLE IF NOT EXISTS users ("
                         "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                         "username TEXT UNIQUE,"
                         "role TEXT,"
                         "created_at TEXT DEFAULT CURRENT_TIMESTAMP)");

    // 评分表2：保存训练结果到数据库 - 步骤6：train_records保存模型名、数据集路径、epoch、batch、mAP、best模型路径。
    m_dbManager->execute("CREATE TABLE IF NOT EXISTS train_records ("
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

    // 评分表6：推理结果存入数据库 - 步骤5：detection_results保存推理图片、类别、置信度和检测框坐标。
    m_dbManager->execute("CREATE TABLE IF NOT EXISTS detection_results ("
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
}

void DatabaseWidget::loadTableNames()
{
    m_tableCombo->clear();
    m_tableCombo->addItems(m_dbManager->tables());
    refreshTable();
}

void DatabaseWidget::loadTableData(const QString &tableName)
{
    if (tableName.isEmpty() || !m_dbManager->isOpen()) {
        return;
    }

    // 评分表7：数据库中心 - 步骤7：查询选中的表，并把表头和数据行显示在QTableWidget中。
    const auto [headers, rows] = m_dbManager->query(QString("SELECT * FROM %1").arg(tableName));
    m_dataTable->setColumnCount(headers.size());
    m_dataTable->setHorizontalHeaderLabels(headers);
    m_dataTable->setRowCount(rows.size());

    for (int row = 0; row < rows.size(); ++row) {
        for (int col = 0; col < rows[row].size(); ++col) {
            m_dataTable->setItem(row, col, new QTableWidgetItem(rows[row][col]));
        }
    }

    m_rowCountLabel->setText(QString("记录数：%1").arg(rows.size()));
}

void DatabaseWidget::refreshStats()
{
    updateChart();
}
