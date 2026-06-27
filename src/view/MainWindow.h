#pragma once
#include <QMainWindow>
#include <QStackedWidget>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QStatusBar>
#include <QHBoxLayout>

class AnnotationWidget;
class TrainWidget;
class QuantizeWidget;
class InferenceWidget;
class DatabaseWidget;

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onNavItemClicked(QListWidgetItem *item);
    void showAbout();

private:
    void setupUI();
    void setupMenuBar();
    void setupNavigationBar();
    void setupStatusBar();
    void addNavItem(const QString &icon, const QString &text);

    QWidget          *m_centralWidget;
    QHBoxLayout      *m_mainLayout;
    QListWidget      *m_navBar;
    QStackedWidget   *m_stackedWidget;
    QLabel           *m_statusLabel;

    AnnotationWidget *m_annotationWidget;
    TrainWidget      *m_trainWidget;
    QuantizeWidget   *m_quantizeWidget;
    InferenceWidget  *m_inferenceWidget;
    DatabaseWidget   *m_databaseWidget;
};
