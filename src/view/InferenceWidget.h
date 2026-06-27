#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextEdit>
#include <QTimer>
#include <QWidget>

#include "../viewmodel/InferenceViewModel.h"

class ResultImageLabel : public QLabel
{
public:
    explicit ResultImageLabel(QWidget *parent = nullptr);
    void setResultPixmap(const QPixmap &pix);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QPixmap m_original;
};

class InferenceWidget : public QWidget
{
public:
    explicit InferenceWidget(QWidget *parent = nullptr);

private slots:
    void selectPythonExecutable();
    void selectModel();
    void selectImage();
    void selectVideo();
    void selectOutputDir();
    void runInference();
    void openCamera();
    void stopCamera();
    void onProcessOutput();
    void onProcessError();
    void onProcessFinished(int exitCode);
    void updateCameraFrame();

private:
    void setupUI();
    QString scriptPath() const;
    QStringList buildPythonCandidates() const;
    void loadResultImage(const QString &path);
    void appendResult(const QString &text, bool isError = false);
    void clearResults();
    bool handleStructuredLine(const QString &line);
    void applyLatestQuantizedModel();
    void saveDetectionsToDatabase(const QJsonArray &detections, const QString &resultPath, double elapsedSeconds);
    QString sqlQuote(const QString &value) const;

    QComboBox *m_pythonCombo = nullptr;
    QPushButton *m_selectPythonBtn = nullptr;
    QLineEdit *m_modelPathEdit = nullptr;
    QPushButton *m_selectModelBtn = nullptr;
    QLineEdit *m_sourceEdit = nullptr;
    QPushButton *m_selectImageBtn = nullptr;
    QPushButton *m_selectVideoBtn = nullptr;
    QPushButton *m_cameraBtn = nullptr;
    QPushButton *m_stopCameraBtn = nullptr;
    QLineEdit *m_outputDirEdit = nullptr;
    QPushButton *m_selectOutputBtn = nullptr;

    QDoubleSpinBox *m_confSpin = nullptr;
    QDoubleSpinBox *m_iouSpin = nullptr;
    QSpinBox *m_imgSizeSpin = nullptr;
    QComboBox *m_deviceCombo = nullptr;
    QCheckBox *m_saveResultChk = nullptr;

    ResultImageLabel *m_resultLabel = nullptr;
    QTableWidget *m_detailTable = nullptr;
    QLabel *m_statsLabel = nullptr;
    QTextEdit *m_logEdit = nullptr;
    QPushButton *m_runBtn = nullptr;

    QLabel *m_statusLabel = nullptr;
    QLabel *m_fpsLabel = nullptr;
    QLabel *m_resultPathLabel = nullptr;

    QProcess *m_process = nullptr;
    InferenceViewModel *m_viewModel = nullptr;
    QProcess *m_cameraProcess = nullptr;
    QTimer *m_cameraTimer = nullptr;
    QString m_lastResultDir;
    QString m_stdoutBuffer;
    QString m_stderrBuffer;
};
