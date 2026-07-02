# 基于 Qt/C++ 与 YOLO 的国际象棋识别平台

本项目是一个桌面端 AI 视觉识别平台，课程项目中主要用于国际象棋棋子识别任务。系统使用 Qt 6 + C++17 开发桌面界面，通过 Python 脚本调用 YOLO 完成模型训练、模型量化和推理测试，并使用 SQLite 保存标注数据、训练记录、量化记录和推理结果。

## 一、技术栈

### 桌面端技术

- Qt 6
- C++17
- Qt Widgets
- Qt SQL
- Qt Network
- qmake
- MinGW
- Qt Creator

### 架构设计

- 使用 MVVM 思路组织代码。
- `View` 负责界面显示和用户操作。
- `ViewModel` 负责连接界面和业务逻辑。
- `Model` 负责数据结构和数据库访问。

### AI 与数据处理技术

- Python
- Ultralytics YOLO
- ONNX
- ONNX Runtime
- OpenCV
- Pillow
- SQLite

## 二、项目目录

```text
AIVisionApp.pro       Qt qmake 项目文件
src/main.cpp          程序入口
src/view/             Qt 界面模块
src/viewmodel/        界面逻辑与业务连接模块
src/model/            数据模型和数据库管理模块
src/utils/            图像处理等工具函数
scripts/              Python 训练、量化、推理脚本
resources/            Qt 资源文件
docs/                 项目说明或演示材料
```

## 三、主要功能

- 数据标注：支持导入国际象棋图片，创建、移动、编辑和删除标注框。
- 类别管理：支持国际象棋棋子类别的选择和更改。
- 图像操作：支持图像缩放、旋转和平移，方便查看棋盘和棋子细节。
- 模型训练：在 Qt 界面中配置数据集、模型、训练轮数、批大小、图片尺寸等参数，并调用 Python 启动 YOLO 训练。
- 训练监控：实时显示训练日志、训练进度和指标信息。
- 模型量化：将训练后的模型导出为 ONNX，并支持量化输出，便于后续推理部署。
- 推理测试：加载图片、视频或摄像头输入，对国际象棋棋子进行识别，并显示检测框、类别和置信度。
- 数据库中心：使用 SQLite 管理标注数据、训练记录、量化记录和推理结果。
- 结果导出：支持将部分数据以 CSV 等形式导出，方便后续分析和课程展示。

## 四、核心界面模块

- `src/view/MainWindow.*`：主窗口，负责菜单栏、侧边导航、页面切换和整体布局。
- `src/view/AnnotationWidget.*`：数据标注界面，负责图片显示、标注框绘制、类别选择和标注保存。
- `src/view/TrainWidget.*`：模型训练界面，负责训练参数输入、训练启动、日志显示和指标展示。
- `src/view/QuantizeWidget.*`：模型量化界面，负责选择模型文件、设置输出目录和执行量化脚本。
- `src/view/InferenceWidget.*`：模型推理测试界面，负责选择模型和输入源，显示识别结果。
- `src/view/DatabaseWidget.*`：数据库中心界面，负责查看和管理数据库中的记录。

## 五、核心数据与业务模块

- `src/model/AnnotationModel.*`：标注数据模型，保存图片路径、类别、标注框坐标等信息。
- `src/model/TrainModel.*`：训练配置和训练结果相关数据模型。
- `src/model/DatabaseManager.*`：SQLite 数据库管理类，负责建表、插入、查询和保存记录。
- `src/viewmodel/AnnotationViewModel.*`：连接标注界面和标注数据。
- `src/viewmodel/TrainViewModel.*`：连接训练界面和训练业务。
- `src/viewmodel/QuantizeViewModel.*`：连接量化界面和量化业务。
- `src/viewmodel/InferenceViewModel.*`：连接推理界面和推理业务。
- `src/utils/ImageUtils.*`：图像常见处理工具，例如缩放、旋转、平移等。

## 六、Python 脚本说明

- `scripts/train_model.py`：调用 YOLO 进行模型训练，Qt 界面会把训练参数传递给该脚本。
- `scripts/quantize_model.py`：将训练后的模型导出为 ONNX，并完成量化相关处理。
- `scripts/infer_quantized.py`：加载量化后的模型，对图片、视频或摄像头输入进行推理。
- `scripts/prepare_dataset.py`：用于整理数据集，生成训练所需的数据结构。
- `scripts/quick_infer.py`：用于快速测试模型推理效果。

整体调用关系：

```text
Qt 界面选择参数
        ↓
C++ 通过 QProcess 启动 Python 脚本
        ↓
Python 调用 YOLO / ONNX Runtime
        ↓
生成训练、量化或推理结果
        ↓
Qt 读取输出并显示在界面中
        ↓
结果保存到 SQLite 数据库
```

## 七、Qt 编译运行方式

### 方式一：使用 Qt Creator

1. 打开 Qt Creator。
2. 选择 `AIVisionApp.pro`。
3. 选择 Qt 6.11.1 MinGW 64-bit Kit。
4. 点击构建并运行。

### 方式二：命令行构建

```bash
qmake AIVisionApp.pro
mingw32-make
```

如果电脑中安装了多个 Qt 版本，需要确认使用的是 Qt 6 对应的 `qmake` 和 MinGW 编译器。

## 八、Python 环境配置

建议使用 Anaconda 或 venv 创建独立环境，例如：

```bash
pip install ultralytics onnx onnxruntime opencv-python pillow
```

在程序界面中需要选择 Python 解释器路径，例如：

```text
D:/Anaconda3/envs/yolo_train/python.exe
```

实际路径以本机环境为准。如果 Python 路径配置错误，训练、量化和推理功能可能无法启动。

## 九、常用输出目录

本项目中常用输出路径如下：

```text
E:/CJLU_YANYI/yan2/QT/train_output   模型训练输出目录
E:/CJLU_YANYI/yan2/QT/quant_output   模型量化输出目录
E:/CJLU_YANYI/yan2/QT/infer_output   推理结果输出目录
```

其中量化结果默认保存到：

```text
E:/CJLU_YANYI/yan2/QT/quant_output
```

## 十、课程项目说明

本项目对应课程报告中的项目二，重点展示 Qt/C++ 桌面应用开发、SQLite 数据管理、Python 脚本调用、YOLO 模型训练、模型量化和国际象棋棋子推理识别等功能。

系统的核心特点是将传统桌面软件界面与 AI 视觉识别流程结合起来。用户可以在 Qt 程序中完成数据标注、模型训练、模型量化、推理测试和结果管理，形成一个较完整的国际象棋识别实验平台。
