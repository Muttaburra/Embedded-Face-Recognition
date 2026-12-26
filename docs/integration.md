# rknn_face_recognition

基于 Luckfox Pico RV1106/RV1103 和 RKNN 的本地人脸检测与识别工程，使用
`model/RetinaFace.rknn` 和 `model/mobilefacenet.rknn` 完成离线人脸注册、
特征匹配和 LCD 显示。

## 代码结构

`src/` 根目录只保留两个程序入口，具体功能按职责拆分：

```text
src/
  face_recog_main.cc       人脸识别入口
  face_register_main.cc    人脸注册入口
  app/                     两个程序的流程控制
  face/                    检测、对齐、特征提取、匹配和短时跟踪
  npu/                     RKNN 模型与 tensor 数据读取
  database/                本地人脸库读写与损坏恢复
  camera/                  USB 摄像头采集
  framebuffer/             LCD framebuffer 输出
  audio/                   madplay 播放、异步提示和身份语音策略
  ui/                      FreeType 文字、LCD 画面和状态绘制
  common/                  路径、退出信号、UTF-8、系统校时等公共能力
```

程序入口只负责调用对应的 App 类。模型推理、数据库、摄像头、显示和音频均为独立
模块；人脸算法中可按类别归类的辅助操作使用类的静态函数。

## 编译 （默认uclibc）

### 
同时构建全部的程序
```bash
make
```

只构建人脸识别程序：

```bash
make recog 
```

只构建人脸注册程序：

```bash
make register
```

## 安装与运行

```bash
make install
./install/bin/face_register
./install/bin/face_recog
```

也可以显式指定摄像头：

```bash
./install/bin/face_register /dev/video0
./install/bin/face_recog /dev/video0
```

模型默认从可执行文件相邻的 `../model` 目录查找

中文字体默认从可执行文件相邻的 `../font/simsun_cn.ttc` 查找

`face_recog` 启动时会将进程时区设置为中国标准时间 UTC+8，并在可执行文件位于
NFS 时，通过写入临时探针文件获取 NFS 服务器时间，然后同步板端系统时间。
非 NFS 运行环境或没有 `clock_settime` 权限时只打印警告，不阻止识别程序启动。

人脸库默认位于可执行文件同级目录的 `face_db.bin`，也可以通过
`FACE_DB_PATH` 环境变量覆盖。

识别阈值可以通过 `FACE_MATCH_THRESHOLD` 和 `FACE_MATCH_MARGIN`
环境变量覆盖，默认值分别为 `0.45` 和 `0.05`。

## 说明

- 打开 framebuffer 后会先显示启动画面；如果界面停在某一步，可根据屏幕提示和终端日志定位初始化失败的位置。
- 按 `Ctrl+C` 会请求检测线程退出；如果底层推理调用在 2 秒内仍未返回，程序会强制结束，避免停在不可中断状态。
- 使用 Rockchip RetinaFace 原厂 anchor priors、bbox 解码和 NMS 后处理。
- 同时兼容 320x320 和 640x640 RetinaFace 模型，当前安装使用 640x640 模型。
- 零拷贝输入输出会按 RKNN 返回的 `w_stride` 访问，兼容带行填充的 tensor。
- 启动时程序会打印模型输入输出 tensor 信息，可用于排查模型格式问题。
- 默认人脸置信度阈值 0.50，NMS 阈值 0.20，可在 `src/face/face_model.h` 中调整。





## 问题与补充

1. 程序运行显示以下相关信息

   ```bash
   [ 2506.735538] rkcif-mipi-lvds: rkcif_update_sensor_info: stream[0] get remote terminal sensor failed!
   [ 2506.735562] stream_cif_mipi_id0: update sensor info failed -19
   [ 2506.735623] rkcif-mipi-lvds: rkcif_update_sensor_info: stream[1] get remote terminal sensor failed!
   [ 2506.735633] stream_cif_mipi_id1: update sensor info failed -19
   [ 2506.735676] rkcif-mipi-lvds: rkcif_update_sensor_info: stream[2] get remote terminal sensor failed!
   [ 2506.735686] stream_cif_mipi_id2: update sensor info failed -19
   [ 2506.735755] rkcif-mipi-lvds: rkcif_update_sensor_info: stream[3] get remote terminal sensor failed!
   ......
   ......
   ```

   **根本原因**：RV1106G3开发板的硬件设备树（Device Tree）默认使能了4路MIPI-CSI接口（id0~id3）。系统启动时，内核驱动会去这些接口上“点名”查找物理连接的MIPI传感器，结果什么都没找到，于是报出 `-19 (ENODEV / No such device)`。

   程序使用USB摄像头进行开发，使用UVC协议，绕过了 rkcif-mipi 硬件链路，对NPU推理和摄像头画面采集没有影响。

2. 

## 本地人脸识别与注册需求汇总

### 1. 总体目标

在 RV1106/RV1103 设备上实现完全离线的人脸检测、注册和识别：

- 人脸检测、特征提取和匹配全部在本地 NPU 完成
- 不使用百度 AI、云端人脸库或其他在线识别服务
- 使用 RetinaFace 检测人脸
- 使用 MobileFaceNet 提取 128 维人脸特征
- 使用本地二进制文件 `face_db.bin` 保存已经注册的人脸
- 只识别画面中面积最大的一张人脸

### 2. 独立进程架构

项目包含两个独立可执行程序：

```text
face_recog      人脸检测、特征提取、人脸匹配和 LCD 显示
face_register   摄像头预览、人脸采集、姓名输入和人脸注册
```

两个进程共享：

```text
RetinaFace.rknn
mobilefacenet.rknn
face_db.bin
```

注册和检测不需要同时运行。注册前手动停止识别进程，注册完成后重新启动识别进程。
同一设备不允许同时运行两个注册进程。

### 3. 编译与安装

```bash
make recog
```

构建人脸识别程序 `face_recog`。

```bash
make register
```

构建人脸注册程序 `face_register`。

```bash
make install
```

复用当前安装目录，同时安装：

```text
install/bin/face_recog
install/bin/face_register
install/model/RetinaFace.rknn
install/model/mobilefacenet.rknn
install/lib/librknnmrt.so
install/audio/capture_ready.mp3
install/audio/capture_success.mp3
install/audio/target_illegal.mp3
install/audio/greeting_morning.mp3
install/audio/greeting_afternoon.mp3
install/audio/greeting_evening.mp3
install/font/simsun_cn.ttc
```

构建阶段不生成 `face_db.bin`。

`make install` 不得覆盖已有 `face_db.bin`。

`make clean` 不得删除 `face_db.bin`、临时数据库文件或备份文件。

### 4. 本地人脸库

数据库使用单个二进制文件，不使用 SQLite 或数据库服务：

```text
<face_recog/face_register 所在目录>/face_db.bin
```

程序通过 `/proc/self/exe` 获取可执行文件目录，再拼接默认数据库路径。

数据库应保存：

- 数据库格式版本
- 人脸特征模型标识
- 特征维度
- UTF-8 姓名
- 每个人的多条归一化人脸特征
- 数据库校验值

每个姓名最多保存 16 条特征模板。新姓名直接保存首条有效模板。数据库文件格式保持不变。

#### 同名模板筛选

`FaceDatabase::AddTemplate` 使用已做 L2 归一化的 128 维特征，通过点积计算新模板与同名各模板的余弦相似度。只取其中的最高分，不跨姓名比较。

| 最高分 | 处理方式 | 屏幕提示 |
| --- | --- | --- |
| 低于 0.50 | 拒绝录入，核对姓名和人脸 | `Identity mismatch` |
| 0.50 至 0.95（含两端） | 加入候选集合，超过 16 条时执行筛选 | 新模板保存成功后显示 `Registered` |
| 高于 0.95 | 拒绝重复录入，建议换角度 | `Duplicate face` |

有 17 条候选模板时，计算所有模板两两之间的相似度，并为每条模板累加它与其余 16 条的相似度。在最相似的一对中，淘汰总分较高的模板。总分相同时保留较早录入的模板。如果淘汰的是新模板，显示 `Template not retained`。

特征维度错误、含非有限值或未通过单位长度检查时显示 `Invalid feature`。上述拒绝或未保留的情况均不写入数据库，按 Enter 可重新采集。

注册阈值由 [face_database.cc](../src/database/face_database.cc) 中的 `kMinIdentitySimilarity` 和 `kDuplicateSimilarity` 控制，独立于实时识别阈值。建议用开发板采集的同人、异人和近重复样本校准。

数据库写入必须采用：

```text
face_db.bin.tmp
    -> 写入并校验
    -> face_db.bin.bak
    -> 原子替换 face_db.bin
```

数据库文件缺失时：

- 识别进程在内存中初始化空库，不主动创建文件
- 注册进程在内存中初始化空库
- 注册首次成功后创建正式的 `face_db.bin`
- 空库状态下，最大人脸最终显示为 `UNKNOWN`

数据库文件存在但校验失败、被截断或格式无效时：

- 在控制台提示用户是否备份并清空损坏数据库
- 用户同意后，先创建带时间戳的备份，再创建空库
- 备份失败时不得清空或覆盖原文件
- 用户拒绝时退出程序，不修改数据库
- 模型版本或数据库版本不兼容不能按普通损坏处理，也不能直接询问清空
- 普通写库时更新 `face_db.bin.bak`；损坏恢复仅生成
  `face_db.bin.corrupt-时间戳`，不得用损坏文件覆盖已有 `.bak`

### 5. 注册进程流程

```text
加载或初始化人脸库
    -> 打开 USB 摄像头和 LCD
    -> LCD 实时显示摄像头预览
    -> 用户在终端按回车
    -> 捕获当前最新画面并在 LCD 中冻结
    -> RetinaFace 检测人脸
```

人脸检测规则：

- 画面中只有一张人脸时直接使用
- 画面中有多张人脸时，只选择面积最大的人脸
- 没有检测到人脸时，LCD 和终端提示重新捕获
- 没有人脸时不得进入姓名输入
- 检测到人脸后，在冻结画面中绘制黄色人脸框供用户确认

检测到有效人脸后：

1. 使用 5 个关键点完成人脸对齐
2. 使用 MobileFaceNet 提取 128 维特征并做 L2 归一化
3. 在终端提示输入姓名
4. 校验姓名
5. 校验特征并筛选模板，仅在保留新模板时更新内存中的人脸库并继续保存
6. 原子写入 `face_db.bin`
7. LCD 显示注册成功
8. 注册进程退出

如果对齐或特征提取失败，不得进入姓名输入，应提示重新捕获。

### 6. 姓名规则

- 姓名允许 ASCII 英文字母、数字和中文汉字
- 不允许空格、下划线、连字符、标点和其他 Unicode 字符
- 姓名不能为空
- 姓名使用 UTF-8 编码存储
- 最大长度为 16 个 Unicode 字符
- 姓名大小写严格区分
- 因此 `Alice` 和 `alice` 是两个不同的注册姓名
- 只有姓名完全相同时才视为同名注册
- 同名注册按[同名模板筛选](#同名模板筛选)规则处理
- 字体不支持姓名中的某个字符时拒绝注册并提示

### 7. 识别进程显示状态

OpenCV 使用 BGR 颜色：

```text
黄色：#FFFF00 -> Scalar(0, 255, 255)
绿色：#00FF00 -> Scalar(0, 255, 0)
红色：#FF0000 -> Scalar(0, 0, 255)
```

显示状态：

```text
检测到人脸，尚未完成识别：
    黄色框，不显示置信度

识别完成，已注册：
    绿色框 + 绿色中英文姓名

识别完成，未注册：
    红色框 + 红色 UNKNOWN
```

不显示人脸检测置信度，也不显示人脸匹配相似度。

文字显示在人脸框上方；顶部空间不足时显示在框下方或框内。
建议给彩色文字增加黑色阴影，但主文字颜色必须保持绿色或红色。

### 7.1 身份语音播报

已注册人员首次从其他身份状态进入已注册状态时播放一次问候语：

```text
05:00-11:59 greeting_morning.mp3
12:00-17:59 greeting_afternoon.mp3
18:00-04:59 greeting_evening.mp3
```

同一个目标持续存在时，每 10 帧重新识别不会重复播放。设备时间无效时不播放
错误问候，等待系统时间校准。

未注册人员的非法提示采用防抖确认：

- 第一次 UNKNOWN 只启动计时，不立即播放
- 同一跟踪目标至少得到两次 UNKNOWN 结果
- UNKNOWN 连续保持至少 1000 ms
- 满足条件后播放一次 `target_illegal.mp3`
- 同一目标持续 UNKNOWN 不重复播放
- 变成 KNOWN、出现新目标或目标消失后清除确认状态
- NPU 失败等没有明确结果的情况不增加 UNKNOWN 确认次数

语音通过异步音频线程播放，不阻塞摄像头读取、NPU 推理和 LCD 显示。

### 8. 单目标检测与短时跟踪

每个处理帧只保留面积最大的一张人脸，其他检测结果忽略。

为解决不同帧之间最大人脸身份不一致的问题，需要增加短时跟踪：

- 使用前后帧人脸框的 IoU 判断是否属于同一目标
- 建议 IoU 大于 0.3 时视为同一目标
- 可以结合人脸框中心点距离作为辅助条件
- 连续 3～5 帧未检测到该目标后清除跟踪状态和识别状态
- 如果新出现的人脸无法与旧目标关联，必须重置为黄色等待重新识别
- 不允许把上一张人脸的姓名或颜色直接继承给无关的新人脸

### 9. 识别时机与状态保持

识别节奏：

- 人脸首次出现：保持黄色，并立即执行一次识别
- 识别完成后：根据结果切换为绿色或红色
- 同一目标持续存在时，每处理 10 帧再次识别一次
- 再次识别期间，保持上一次的颜色和姓名，不闪回黄色
- 再次识别完成后，只有结果明确时才更新显示
- NPU 调用失败、识别超时或匹配结果不明确时，保留上一次的有效状态
- 不允许因为单次识别失败而将已注册人脸错误标红

每次识别结果需要同时满足：

- 最高余弦相似度达到设定阈值
- 最高匹配与第二名保持最小差距
- 结果经过必要的时间稳定性判断

最终阈值需要在设备上用已注册人员和陌生人样本进行校准。

### 10. NPU 使用规则

- RetinaFace 每个处理帧执行一次
- MobileFaceNet 在人脸首次出现时执行一次
- 同一人脸持续存在时，每 10 帧执行一次 MobileFaceNet
- 人脸库为空时可以直接判定为 `UNKNOWN`，不必执行 MobileFaceNet
- 注册进程只在用户按回车捕获到有效人脸后执行 NPU
- 注册进程和识别进程默认不并发运行，不需要实现 NPU 并发调度
- 识别进程在启动时读取 `face_db.bin`
- 因注册和识别手动切换运行，不要求识别进程运行时热加载数据库

### 11. 错误处理

- 摄像头打不开：提示错误并退出
- framebuffer 打不开：提示错误并退出
- RetinaFace 初始化失败：提示错误并退出
- MobileFaceNet 初始化失败：提示错误并退出
- 中文字体初始化失败：提示错误并退出
- 注册时未检测到人脸：提示重新捕获
- 人脸太小、对齐失败或特征提取失败：提示重新捕获
- 数据库损坏：按前述规则询问是否备份并清空
- 数据库备份失败：拒绝修改原数据库
- 数据库写入失败：保留原数据库和临时文件，提示用户
- 识别失败：保留上一次有效显示状态
