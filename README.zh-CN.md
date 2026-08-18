# custom-audio-capture-and-rendering

[English](README.md)

跨平台音频设备层（**cadl**，Cross-platform Audio Device Layer）：一个小型 C++ 库，
让 App 在 **iOS**、**Android**、**HarmonyOS** 三端用同一套 API 直接控制麦克风采集
与扬声器播放。

它是构建 RTC「自定义音频采集与渲染」所需的设备层：自己采集 PCM 送往任意去处，
接收任意来源的 PCM 自行渲染。

## 特性

- 一对 C++ 接口：`cadl::IAudioCapture` / `cadl::IAudioPlayback`，编译期按平台选择后端。
- 后端：AVAudioEngine（iOS）、OpenSL ES（Android）、OHAudio（HarmonyOS）、host stub（单测）。
- 16-bit 小端 PCM，按 10 ms 帧交付/消费。
- 原始 PCM dump，便于现场问题排查。
- 无第三方运行时依赖；不含 RTC SDK，不含音频处理算法。

## 目录结构

```
include/cadl/     公开头文件（全部 API）
src/              库实现（core / util / 平台后端）
tests/            GoogleTest 单元测试
samples/          最小可运行示例 App（ios / android / hmos）
docs/             架构、接入与验收文档
```

## 快速开始

```bash
git clone <repo-url> && cd custom-audio-capture-and-rendering
./scripts/run_host_tests.sh     # 在 host 上构建并运行单元测试
```

各平台接入指南：[docs/integration-ios.md](docs/integration-ios.md)、
[docs/integration-android.md](docs/integration-android.md)、
[docs/integration-hmos.md](docs/integration-hmos.md)。

## 文档

- [架构](docs/architecture.md)
- [快速上手](docs/getting-started.md)
- [构建](docs/building.md)
- [API 参考](docs/api-reference.md)
- [设计决策](docs/design-decisions.md)
- [常见问题](docs/faq.md)

## 许可证

[Apache License 2.0](LICENSE)
