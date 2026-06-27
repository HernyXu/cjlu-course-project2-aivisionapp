# 评分表0：使用Qt、C++开发桌面应用程序 - 步骤1：声明Qt模块，widgets负责桌面界面，sql负责数据库，network负责进程/通信辅助。
QT += core gui widgets sql network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# 评分表0：使用Qt、C++开发桌面应用程序 - 步骤2：声明项目使用C++17标准编译。
CONFIG += c++17
CONFIG += no_moc_predefs

QMAKE_CXX = E:/QT/Tools/mingw1310_64/bin/g++.exe
QMAKE_LINK = E:/QT/Tools/mingw1310_64/bin/g++.exe
QMAKE_CC = E:/QT/Tools/mingw1310_64/bin/gcc.exe
QMAKE_AR = E:/QT/Tools/mingw1310_64/bin/ar.exe
QMAKE_RANLIB = E:/QT/Tools/mingw1310_64/bin/ranlib.exe
QMAKE_STRIP = E:/QT/Tools/mingw1310_64/bin/strip.exe

TARGET = AIVisionApp
TEMPLATE = app

# 评分表0：使用Qt、C++开发桌面应用程序 - 步骤3：SOURCES里的.cpp文件是参与编译的功能实现代码。
SOURCES += \
    src/main.cpp \
    src/view/MainWindow.cpp \
    src/view/AnnotationWidget.cpp \
    src/view/TrainWidget.cpp \
    src/view/QuantizeWidget.cpp \
    src/view/InferenceWidget.cpp \
    src/view/DatabaseWidget.cpp \
    src/viewmodel/AnnotationViewModel.cpp \
    src/viewmodel/TrainViewModel.cpp \
    src/viewmodel/QuantizeViewModel.cpp \
    src/viewmodel/InferenceViewModel.cpp \
    src/model/DatabaseManager.cpp \
    src/model/AnnotationModel.cpp \
    src/model/TrainModel.cpp \
    src/utils/ImageUtils.cpp

# 评分表0：使用Qt、C++开发桌面应用程序 - 步骤4：HEADERS里的.h文件声明类、成员变量和函数接口。
HEADERS += \
    src/view/MainWindow.h \
    src/view/AnnotationWidget.h \
    src/view/TrainWidget.h \
    src/view/QuantizeWidget.h \
    src/view/InferenceWidget.h \
    src/view/DatabaseWidget.h \
    src/viewmodel/AnnotationViewModel.h \
    src/viewmodel/TrainViewModel.h \
    src/viewmodel/QuantizeViewModel.h \
    src/viewmodel/InferenceViewModel.h \
    src/model/DatabaseManager.h \
    src/model/AnnotationModel.h \
    src/model/TrainModel.h \
    src/utils/ImageUtils.h

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

win32 {
    # 评分表2：C++调用Python训练程序 - 步骤0：编译后复制scripts目录，保证exe旁边能找到Python脚本。
    scriptsRelease.commands = $(COPY_DIR) $$shell_path($$PWD/scripts) $$shell_path($$OUT_PWD/release/scripts)
    scriptsDebug.commands = $(COPY_DIR) $$shell_path($$PWD/scripts) $$shell_path($$OUT_PWD/debug/scripts)
    CONFIG(debug, debug|release) {
        QMAKE_POST_LINK += $$scriptsDebug.commands
    } else {
        QMAKE_POST_LINK += $$scriptsRelease.commands
    }
}
