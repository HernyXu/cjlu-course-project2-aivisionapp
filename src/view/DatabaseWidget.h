#pragma once
#include <QWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QTableWidget>
#include <QLabel>
#include <QComboBox>
#include <QGroupBox>
#include <QTextEdit>
#include <QDateEdit>
#include "../model/DatabaseManager.h"

// 简单折线/柱状图控件（原生QPainter实现，无需Qt Charts模块）
class ChartWidget : public QWidget
{
public:
    enum ChartType { BarChart, LineChart, PieChart };
    explicit ChartWidget(QWidget *parent = nullptr);
    void setData(const QStringList &labels, const QList<double> &values,
                 const QString &title = "", ChartType type = BarChart);
    void setChartType(ChartType t) { m_type = t; update(); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QStringList    m_labels;
    QList<double>  m_values;
    QString        m_title;
    ChartType      m_type = BarChart;

    static const QList<QColor> PALETTE;
};

class DatabaseWidget : public QWidget
{
public:
    explicit DatabaseWidget(QWidget *parent = nullptr);

private slots:
    void connectDB();
    void disconnectDB();
    void selectDBFile();
    void refreshTable();
    void executeQuery();
    void insertSampleData();
    void exportCSV();
    void onTableChanged(int row, int col);
    void updateChart();
    void onChartTypeChanged(int index);

private:
    void setupUI();
    void setupDatabase();
    void loadTableNames();
    void loadTableData(const QString &tableName);
    void refreshStats();

    // DB连接
    QLineEdit    *m_dbPathEdit;
    QPushButton  *m_selectDBBtn;
    QPushButton  *m_connectBtn;
    QPushButton  *m_disconnectBtn;
    QLabel       *m_connStatusLabel;

    // 表格选择
    QComboBox    *m_tableCombo;
    QPushButton  *m_refreshBtn;
    QPushButton  *m_insertSampleBtn;
    QPushButton  *m_exportCSVBtn;

    // 数据表格
    QTableWidget *m_dataTable;
    QLabel       *m_rowCountLabel;

    // SQL查询
    QLineEdit    *m_queryEdit;
    QPushButton  *m_execQueryBtn;
    QTextEdit    *m_queryResultEdit;

    // 可视化
    ChartWidget  *m_chartWidget;
    QComboBox    *m_chartTypeCombo;
    QComboBox    *m_chartDataCombo;
    QPushButton  *m_refreshChartBtn;

    // 统计标签
    QLabel       *m_statsLabel;

    DatabaseManager *m_dbManager;
};
