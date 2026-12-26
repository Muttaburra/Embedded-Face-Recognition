# 编译与运行环境

## Ubuntu 主机

安装 GNU Make 和基础构建工具，解压与板端 ABI 匹配的 Rockchip ARM 交叉工具链。下面的路径是示例，请替换为自己的安装路径。

~~~sh
sudo apt update
sudo apt install build-essential
export PATH="/opt/arm-rockchip830-linux-uclibcgnueabihf/bin:$PATH"
arm-rockchip830-linux-uclibcgnueabihf-gcc --version
arm-rockchip830-linux-uclibcgnueabihf-g++ --version
~~~

## 补齐本地依赖

下表按开发时的原始包列出相对路径。只复制指定目录或文件，保持大小写。不要覆盖仓库源码或复制旧的 .git 目录。没有这些包的用户需要从板卡 SDK 或模型提供方获得兼容版本。

| 目标目录 | 来源 | 需在目标目录下恢复的相对路径 |
| --- | --- | --- |
| 项目根目录 | face-recognition.tar.gz 内的 face-recognition | include/opencv2/、include/rknn/、lib/uclibc/、third_party/freetype/、third_party/jpeg_turbo/ |
| 项目根目录 | 同上或获授权的兼容资源 | model/RetinaFace.rknn、model/mobilefacenet.rknn、font/simsun_cn.ttc、audio/ 下的提示音 |
| tests/camera | camera_test.zip | Include/opencv2/、Lib/lib/ |
| tests/detection | instance_code_clean.zip | include/opencv2/、include/rknn/、lib/uclibc/、third_party/jpeg_turbo/、model/RetinaFace.rknn |

根目录的 audio/ 需要 capture_ready.mp3、capture_success.mp3、greeting_morning.mp3、greeting_afternoon.mp3、greeting_evening.mp3，可另放 target_illegal.mp3。请按 Makefile 中的名称准备。不要将音频放在 src/audio/ 中。

## 开发板

使用匹配 uClibc 的 Linux 固件，检查 /dev/fb0、UVC 摄像头 /dev/video*、/sys/class/leds/work/ 和 /usr/bin/madplay。LED 控制需要对应节点的写权限。检测和识别还需匹配的 NPU 驱动与 RKNN Runtime。单独运行检测测试时将模型复制到程序当前目录，并确保动态加载器可以找到 librknnmrt.so。

先执行 make -C tests/led 和 make -C tests/framebuffer 即可测试不依赖 OpenCV 的两个模块。编译集成程序时在根目录执行 make，再执行 make install。若更换工具链或 ABI，先 make clean 并同时替换依赖库。

## 主机核心测试

在 Ubuntu 主机的项目根目录运行以下命令。只需要 C++11 编译器，测试使用合成向量，在独立临时目录内读写测试库，无需模型、摄像头或 NPU。

```sh
(
    set -eu
    work=$(mktemp -d)
    g++ -std=c++11 -O2 -Wall -Wextra -Isrc tools/test_face_core.cc \
        src/database/face_database.cc src/face/face_matcher.cc \
        src/face/face_tracker.cc src/common/utf8_text.cc \
        src/audio/recognition_audio_policy.cc -o "$work/core"
    cd "$work"
    ./core
    rm ./core
    cd /
    rmdir "$work"
)
```

成功时输出 `face core tests passed`。覆盖姓名校验、拒绝重复和身份不符的模板、数据库读写与损坏检测、匹配、跟踪及语音策略。模型文件的校验值和平台标记见[模型说明](models.md)。
