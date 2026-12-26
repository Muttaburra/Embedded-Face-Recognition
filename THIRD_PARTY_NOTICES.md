# 第三方代码与资源声明

根目录 [MIT 许可](LICENSE) 适用于 Muttaburra 有权许可的原创部分。以下代码、数据和外部资源单独列明。引用上游项目供查阅，不表示项目获得其背书或取得模型分发许可。

## Rockchip 示例代码

Copyright (c) 2023 by Rockchip Electronics Co., Ltd. All Rights Reserved.

以下文件保留原版权声明，按 [Apache License 2.0](LICENSES/Apache-2.0.txt) 提供。

| 文件 | 本地来源 |
| --- | --- |
| [主项目接口头](include/retinaface_facenet.h) | `face-recognition.tar.gz` 中的 `face-recognition/include/retinaface_facenet.h` |
| [测试接口头](tests/detection/include/retinaface_facenet.h) | `instance_code/include/retinaface_facenet.h` |
| [特征提取示例](tests/detection/src/facenet.cc) | `instance_code/src/facenet.cc` |
| [检测示例](tests/detection/src/retinaface.cc) | `instance_code/src/retinaface.cc` |

2026 年，Muttaburra 在上述文件中补充了许可标识和来源说明，未改变其执行逻辑。这里记录的是相对本地样本的变动。尚未定位最初的上游提交。现有来源中未确认适用的独立 NOTICE，发布前请向来源方核对并保留适用声明。可查阅 [Apache 2.0 第 4 节](https://www.apache.org/licenses/LICENSE-2.0#redistribution)。

## 先验框数据

[主程序](include/rknn_box_priors.h)和[检测测试](tests/detection/include/rknn_box_priors.h)使用相同的数据表。两份文件均与 Rockchip [RKNN Model Zoo 的 RetinaFace 先验框头文件](https://github.com/airockchip/rknn_model_zoo/blob/837db8e992815ff8647eadb709f07067f4bc3a71/examples/RetinaFace/cpp/rknn_box_priors.h) 逐字节一致。三者的 Git blob ID 均为 `8db5b1e703ebb5e709623782791ea61d861cc5df`。本项目保留原文件内容，按该版本的[仓库许可](https://github.com/airockchip/rknn_model_zoo/blob/837db8e992815ff8647eadb709f07067f4bc3a71/LICENSE)附上 [Apache-2.0 全文](LICENSES/Apache-2.0.txt)。在该版本的文件树中未发现独立 NOTICE。这项比对仅适用于这两份先验框头文件。

[官方示例说明](https://github.com/airockchip/rknn_model_zoo/blob/837db8e992815ff8647eadb709f07067f4bc3a71/examples/RetinaFace/README.md) 指向 [PriorBox 生成代码](https://github.com/airockchip/rknn_model_zoo/blob/837db8e992815ff8647eadb709f07067f4bc3a71/examples/RetinaFace/python/RetinaFace.py)。已逐行验证两组数据。输入边长为 320 和 640 时分别有 4,200 和 16,800 行。按步长 `s = 8, 16, 32` 遍历网格，每格取边长 `s²/4` 和 `s²/2`，中心为 `((x+0.5)s, (y+0.5)s)`。中心坐标和宽高除以输入边长并保留六位小数，即可复现全部数值。数值一致性不能证明来源授权。

## 外部依赖

RKNN Toolkit2 使用单独的 [RKNN SDK License](https://github.com/airockchip/rknn-toolkit2/blob/2c723177a94fac65cbc036d722907ddbc91980cf/LICENSE)。请核对实际安装的 SDK 和 Runtime 版本随附的条款，不要将 Model Zoo 的 Apache-2.0 许可套用于 SDK 或模型权重。

编译和部署所需的第三方资源由使用者单独准备。发布固件或安装包时，请按实际版本核查各自许可，尤其是静态链接的 libturbojpeg、动态库、单独调用的 madplay、字体、录音和[模型权重](docs/models.md)。`make install` 会复制本地资源，生成的目录不可直接当作源码发布包。
