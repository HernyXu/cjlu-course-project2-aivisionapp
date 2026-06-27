#include <QApplication>
#include <QFont>

#include "view/MainWindow.h"

int main(int argc, char *argv[])
{
    // 评分表0：使用Qt、C++开发桌面应用程序 - 步骤5：程序从main函数启动，先创建QApplication。
    QApplication app(argc, argv);

    // 评分表3：菜单、工具栏、状态栏、视图的布局合理 - 步骤10：设置全局字体和界面样式。
    QFont font("Microsoft YaHei UI");
    font.setPixelSize(14);
    app.setFont(font);

    app.setStyleSheet(
        "QMainWindow, QWidget {"
        "  background: #ffffff;"
        "  color: #1f2937;"
        "}"
        "QMenuBar {"
        "  background: #ffffff;"
        "  border-bottom: 1px solid #e5e7eb;"
        "}"
        "QMenuBar::item {"
        "  padding: 6px 12px;"
        "  background: transparent;"
        "}"
        "QMenuBar::item:selected {"
        "  background: #f3f4f6;"
        "  border-radius: 6px;"
        "}"
        "QMenu {"
        "  background: #ffffff;"
        "  border: 1px solid #e5e7eb;"
        "}"
        "QMenu::item:selected {"
        "  background: #eff6ff;"
        "}"
        "QPushButton {"
        "  background: #1d4ed8;"
        "  color: #ffffff;"
        "  border: none;"
        "  border-radius: 10px;"
        "  padding: 8px 16px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "  background: #1e40af;"
        "}"
        "QPushButton:disabled {"
        "  background: #bfdbfe;"
        "  color: #eff6ff;"
        "}"
        "QLineEdit, QTextEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTableWidget {"
        "  background: #ffffff;"
        "  border: 1px solid #d1d5db;"
        "  border-radius: 10px;"
        "  padding: 6px 8px;"
        "}"
        "QLineEdit:focus, QTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {"
        "  border: 1px solid #2563eb;"
        "}"
        "QGroupBox {"
        "  background: #ffffff;"
        "  border: 1px solid #e5e7eb;"
        "  border-radius: 14px;"
        "  margin-top: 14px;"
        "  padding-top: 14px;"
        "  font-weight: 700;"
        "}"
        "QGroupBox::title {"
        "  left: 14px;"
        "  padding: 0 6px;"
        "  color: #111827;"
        "}"
        "QProgressBar {"
        "  border: 1px solid #dbeafe;"
        "  border-radius: 8px;"
        "  text-align: center;"
        "  background: #eff6ff;"
        "}"
        "QProgressBar::chunk {"
        "  background: #2563eb;"
        "  border-radius: 7px;"
        "}"
        "QStatusBar {"
        "  background: #ffffff;"
        "  border-top: 1px solid #e5e7eb;"
        "}"
        "QHeaderView::section {"
        "  background: #f9fafb;"
        "  border: none;"
        "  border-bottom: 1px solid #e5e7eb;"
        "  padding: 8px;"
        "  font-weight: 600;"
        "}"
        "QTableWidget {"
        "  gridline-color: #eef2f7;"
        "}"
        "QListWidget {"
        "  background: #ffffff;"
        "  border: 1px solid #e5e7eb;"
        "  border-radius: 14px;"
        "  padding: 6px;"
        "}"
        "QListWidget::item {"
        "  padding: 10px 12px;"
        "  border-radius: 10px;"
        "}"
        "QListWidget::item:selected {"
        "  background: #eff6ff;"
        "  color: #1d4ed8;"
        "}"
        "QListWidget::item:hover:!selected {"
        "  background: #f8fafc;"
        "}"
    );

    // 评分表0：使用Qt、C++开发桌面应用程序 - 步骤6：创建并显示主窗口MainWindow。
    MainWindow window;
    window.setWindowTitle("AI视觉平台");
    window.resize(1440, 920);
    window.show();

    return app.exec();
}
