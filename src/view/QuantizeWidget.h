#pragma once

#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTextEdit>
#include <QWidget>

#include "../viewmodel/QuantizeViewModel.h"

class QuantizeWidget : public QWidget
{
public:
    explicit QuantizeWidget(QWidget *parent = nullptr);

private slots:
    void selectPythonExecutable();
    void selectModelFile();
    void selectOutputDir();
    void selectCalibDataDir();
    void startQuantize();
    void onProcessOutput();
    void onProcessError();
    void onProcessFinished(int exitCode);

private:
    void setupUI();
    QString scriptPath() const;
    bool handleStructuredLine(const QString &line);
    void appendLog(const QString &text, bool isError = false);
    QStringList buildPythonCandidates() const;

    QComboBox *m_pythonCombo = nullptr;
    QPushButton *m_selectPythonBtn = nullptr;
    QLineEdit *m_modelPathEdit = nullptr;
    QPushButton *m_selectModelBtn = nullptr;
    QLineEdit *m_outputDirEdit = nullptr;
    QPushButton *m_selectOutputBtn = nullptr;
    QLineEdit *m_calibDataEdit = nullptr;
    QPushButton *m_selectCalibBtn = nullptr;
    QComboBox *m_quantTypeCombo = nullptr;
    QComboBox *m_formatCombo = nullptr;
    QSpinBox *m_imgSizeSpin = nullptr;

    QTextEdit *m_logEdit = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_stageLabel = nullptr;
    QLabel *m_outputModelLabel = nullptr;
    QPushButton *m_startBtn = nullptr;

    QProcess *m_process = nullptr;
    QuantizeViewModel *m_viewModel = nullptr;
    QString m_stdoutBuffer;
    QString m_stderrBuffer;
};
