# RKNN 模型来源与校验

仓库不分发模型。主程序从部署目录的 `model/` 读取以下两个文件。独立检测测试只需要第一个文件，路径由命令行指定。

| 文件 | 用途 | 本地样本平台标记 | 输入形状 | 字节数 |
| --- | --- | --- | --- | ---: |
| `RetinaFace.rknn` | 人脸框和五点关键点 | rv1106 | 1×3×640×640 | 651491 |
| `mobilefacenet.rknn` | 128 维特征 | rv1103 | 1×3×160×160 | 3557710 |

## 可验证的来源

`face-recognition.tar.gz` 的 `face-recognition/model/` 与本地 `instance_code/model/` 中的同名文件逐字节一致。两个文件均含编译器 1.6.0 标记和整数类型的量化字段。无法据此确定转换执行者、完整量化配置或校准数据。主程序使用这两个现成的 RKNN 文件。替换模型时先在目标板验证加载、输入预处理和输出布局，尤其要确认 rv1103 标记的样本能否在目标固件上运行。

在项目根目录运行 `sha256sum model/RetinaFace.rknn model/mobilefacenet.rknn` 可与本地参考样本对照。

```text
e36603e131196e81d8efe28b04407df34bdd44bc1f75a9ccb67e8413a1f90bf5  model/RetinaFace.rknn
f8a37f52cda1eb55f061d34324de99289d4e02b43aacc6571610c2fe4d9da41b  model/mobilefacenet.rknn
```

## 分发前待核实

两个模型的原始下载地址、权重提供者、使用条款、再分发权限和是否由项目作者自行转换或量化均未确认。文件名和校验值只用于识别样本。请向原提供者索取来源链接、版本、许可文本、转换记录和适用限制。取得授权前请勿将模型随源码、安装包或 Release 上传。

## 官方仓库核对结果

- [Model Zoo 的 RetinaFace 示例](https://github.com/airockchip/rknn_model_zoo/blob/837db8e992815ff8647eadb709f07067f4bc3a71/examples/RetinaFace/README.md)列出了 `RetinaFace_mobile320.onnx` 和 `RetinaFace_resnet50_320.onnx`。[下载脚本](https://github.com/airockchip/rknn_model_zoo/blob/837db8e992815ff8647eadb709f07067f4bc3a71/examples/RetinaFace/model/download_model.sh)获取前者。示例支持 640 输入的先验框，但这无法确定本地 640×640 RKNN 文件的原始权重或转换过程。
- [RKNN Toolkit2](https://github.com/airockchip/rknn-toolkit2/blob/2c723177a94fac65cbc036d722907ddbc91980cf/README.md)提供转换和部署工具，适用[独立的 SDK 许可](https://github.com/airockchip/rknn-toolkit2/blob/2c723177a94fac65cbc036d722907ddbc91980cf/LICENSE)。在这两个固定版本的文件树中均未找到同名的 `mobilefacenet.rknn` 或 `RetinaFace.rknn`。
- 已匹配的[先验框头文件](../THIRD_PARTY_NOTICES.md#先验框数据)是检测后处理数据，不能用来证明模型权重来源。替换特征模型后需重新采集模板并校准阈值。
