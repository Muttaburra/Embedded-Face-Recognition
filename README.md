# Embedded Face Recognition

基于 Luckfox Pico 和 Rockchip RKNN 的离线人脸注册与识别系统。USB 摄像头通过 V4L2 采集图像，RetinaFace 定位人脸及五个关键点，对齐后由 MobileFaceNet 提取 128 维特征。程序在开发板上匹配本地人脸库，通过 LCD 和语音反馈结果。

## 从哪里开始

1. 在 Ubuntu 准备 [交叉编译环境和本地资源](docs/environment.md)。仓库只包含源码和文档，模型、库、字体和媒体需另行准备。
2. 先运行下表中的独立测试，逐项确认外设与推理环境。
3. 回到根目录执行 `make && make install`，把 install 目录整体复制至开发板。进入 install/bin 后先运行 ./face_register 注册，退出后运行 ./face_recog 识别。timeset 是独立校时工具。
4. 参阅 [集成说明和设计要求](docs/integration.md) 了解跟踪、注册、匹配和语音策略。设计要求不代表实机验证结果。

## 独立测试

在 Ubuntu 进入对应目录执行 make，再把生成的程序复制到开发板运行。摄像头测试默认关闭准星叠加。

| 目录 | 板端命令 | 验证内容 |
| --- | --- | --- |
| tests/led | ./ledctl --on 或 ./ledctl --off | work 指示灯亮灭 |
| tests/framebuffer | ./fb_test | 左上角 480×480 区域显示八条彩条，需要 32 bpp |
| tests/audio | ./test sample.mp3 | 播放自备音频 |
| tests/camera | ./bin | LCD 实时预览，Ctrl+C 退出 |
| tests/detection | ./bin RetinaFace.rknn input.jpg output.jpg | 在本地图片上检测人脸并保存标注图，不进行身份识别 |

## 数据与来源

请仅使用经授权的测试样本。注册库 face_db.bin、备份、输入照片和检测结果均留在本机。图片转成 C 数组后仍可还原，提交前请检查暂存区。第三方示例、模型和 SDK 的许可由原作者规定，仓库未附带这些二进制资源。
