# 嵌入式人脸识别系统

基于 Luckfox Pico、Rockchip RKNN 和嵌入式 Linux 的离线人脸注册与识别系统。USB 摄像头采集画面，开发板在本地完成检测、特征提取和身份匹配，通过 LCD 显示识别结果并播放语音提示。识别过程无需连接云端服务。

[环境搭建](docs/environment.md) · [集成说明](docs/integration.md) · [模型说明](tests/detection/model/README.md) · [独立测试](#独立测试)

## 从注册到识别

- **注册** — 在摄像头预览中按回车采集人脸，按终端提示输入姓名。同一人可以保存多份特征模板，用于覆盖不同角度和光照条件。
- **识别** — 程序将当前人脸与本地模板逐一比较，在屏幕上标出人脸位置和匹配结果。短时跟踪用于减少相邻帧间的显示跳变。
- **反馈** — FreeType 负责中英文文字渲染，独立的音频线程处理语音播放，画面更新无需等待提示音结束。

## 系统架构

注册与识别是两个独立程序，共用摄像头、模型推理和人脸数据库模块。下图展示一张人脸从采集到存储或比对的主要数据流。

```mermaid
flowchart TD
    A["USB 摄像头 · V4L2 采集"] --> B["RetinaFace 检测人脸和五个关键点"]
    B --> C["按关键点对齐并缩放人脸"]
    C --> D["MobileFaceNet 提取 128 维特征"]
    D -->|注册| E["校验同名特征并筛选模板"]
    E -->|保留新模板| F[("本地人脸库")]
    D -->|识别| G["计算余弦相似度"]
    F --> G
    G --> H["判断身份并更新跟踪状态"]
    H --> I["LCD 显示"]
    H --> J["异步语音提示"]
```

### 如何判断是不是同一个人

| 模型 | 本项目的输入尺寸 | 输出及用途 |
| --- | --- | --- |
| RetinaFace | 640 × 640 | 给出人脸框和五个关键点，用于定位和对齐 |
| MobileFaceNet | 160 × 160 | 将对齐后的人脸转换成 128 维特征向量，用于比较相似程度 |

[匹配模块](src/face/face_matcher.cc) 先计算当前特征与每份模板的余弦相似度，再取每个人的最高分进行排名。最高分必须达到阈值。当库中有多名候选人时，第一名还要与第二名拉开足够差距。这样可以避免两人得分接近时仅凭微小优势确认身份。

## 硬件与软件

| 环节 | 本项目使用的设备或技术 |
| --- | --- |
| 板端运行 | Rockchip RV1106、嵌入式 Linux、RKNN Runtime 与 NPU |
| 图像采集与处理 | USB 摄像头、V4L2、OpenCV、libjpeg-turbo |
| 画面与声音 | 480 × 480 LCD、Framebuffer、FreeType、音频输出设备、madplay |
| 开发与部署 | Ubuntu、C/C++、GNU Make、ARM 交叉编译工具链、ADB |

## 编译与运行

仓库提供源码与构建脚本。首次编译前请按照 [环境搭建说明](docs/environment.md) 补齐目标平台的头文件、库、模型、字体及提示音。默认构建使用 uClibc，工具链和依赖库应与板端固件匹配。

### 1. 在 Ubuntu 中交叉编译

在项目根目录执行以下命令。程序、模型及运行资源会按板端需要的目录结构整理到 `install/`。

```sh
arm-rockchip830-linux-uclibcgnueabihf-g++ --version
make && make install
```

### 2. 将程序传到开发板

如果使用 ADB，在能访问编译产物且已连接开发板的主机上执行以下命令。示例使用临时目录，重启后数据可能丢失。

```sh
adb devices
adb shell "mkdir -p /tmp/face-demo"
adb push install/. /tmp/face-demo/
adb shell
```

### 3. 在板端注册并识别

进入开发板终端后运行注册程序。

```sh
cd /tmp/face-demo/bin
chmod +x face_register face_recog
./face_register
```

看到预览后按 **Enter** 捕获人脸，根据提示输入姓名。注册成功后程序自动退出并释放摄像头。要为同一人补录其他角度，请再次运行 `./face_register` 并输入完全相同的姓名。

每个姓名最多保留 16 份模板。同名补录时，程序将新特征与该姓名下的模板逐一比较。最高余弦相似度低于 0.50 时，请核对姓名和画面中的人脸。高于 0.95 时，请换个角度。两个边界值都能通过初筛。满库后程序会从最相似的一对中淘汰冗余度较高的一份。若新模板未被保留，原记录不变，可按 **Enter** 重新采集。详见[模板筛选规则](docs/integration.md#同名模板筛选)。

完成注册后启动识别程序。

```sh
./face_recog
```

如果自动选择的摄像头不正确，可以显式指定设备，例如 `./face_recog /dev/video0`。需要长期保留注册数据时，请将程序和数据库部署到可写的持久化存储。

## 独立测试

每个测试目录都有自己的 Makefile。在 Ubuntu 项目根目录执行 `make -C tests/led` 即可单独编译 LED 测试。其他模块只需替换目录名。将生成的程序和所需资源复制到开发板后，在对应目录执行下表中的命令。

| 模块 | 板端命令 | 预期现象或用途 |
| --- | --- | --- |
| [LED](tests/led) | `./ledctl --on`、`./ledctl --off` | 控制 work 指示灯亮灭 |
| [屏幕](tests/framebuffer) | `./fb_test` | 左上角 480 × 480 区域显示八条彩条，需要 32 bpp |
| [音频](tests/audio) | `./test sample.mp3` | 通过 madplay 播放自备音频 |
| [摄像头](tests/camera) | `./bin` | LCD 实时预览，默认关闭准星叠加，按 Ctrl+C 退出 |
| [人脸检测](tests/detection) | `./bin RetinaFace.rknn input.jpg output.jpg` | 在本地图片上检测人脸并保存标注图，此测试不判断身份 |

## 源码导航

| 目录 | 职责 |
| --- | --- |
| [src/app](src/app) | 注册与识别程序的初始化、运行循环和退出处理 |
| [src/camera](src/camera)、[src/framebuffer](src/framebuffer)、[src/ui](src/ui) | 视频采集、屏幕输出和文字绘制 |
| [src/npu](src/npu)、[src/face](src/face) | RKNN 推理、检测、对齐、特征提取、匹配与跟踪 |
| [src/database](src/database)、[src/audio](src/audio) | 本地模板管理与语音反馈 |
| [src/common](src/common)、[tools](tools) | 路径、信号、校时等公共功能及辅助测试工具 |

## 数据与第三方资源

仅使用经授权的样本。照片、标注结果、人脸特征库 `face_db.bin` 及其备份应留在本地。图片转成 C 数组后仍可还原，提交前请检查暂存区。模型、字体、音频及第三方二进制库未随仓库分发，使用前请核对各自的许可和平台兼容性。

数据库以二进制明文保存姓名和人脸特征。请通过 `FACE_DB_PATH` 指向仅运行用户可访问的目录中的文件，设置 `umask 077`，并同样保护已有数据库、备份和损坏副本。公开问题反馈时请使用合成数据，移除姓名、照片、向量及设备信息。当前流程没有活体检测，请勿将识别结果作为高风险操作的唯一凭据。

## 许可与致谢

原创部分采用 [MIT 许可](LICENSE)。Rockchip 示例代码和 RetinaFace 先验框表适用 [Apache-2.0 许可](LICENSES/Apache-2.0.txt)。RKNN Toolkit2 另有 [SDK 许可](https://github.com/airockchip/rknn-toolkit2/blob/2c723177a94fac65cbc036d722907ddbc91980cf/LICENSE)。详见[第三方声明](THIRD_PARTY_NOTICES.md)和[模型来源与校验](docs/models.md)。

| 项目 | 用途 |
| --- | --- |
| [RKNN Toolkit2](https://github.com/airockchip/rknn-toolkit2) | RKNN 转换工具和板端运行环境 |
| [RKNN Model Zoo](https://github.com/airockchip/rknn_model_zoo) | RetinaFace 先验框表及部署示例 |
| [OpenCV](https://opencv.org/) | 图像处理与人脸对齐 |
| [FreeType](https://freetype.org/) | 字体渲染 |
| [libjpeg-turbo](https://libjpeg-turbo.org/) | JPEG 解码 |

不连接开发板也可以运行[主机核心测试](docs/environment.md#主机核心测试)。
