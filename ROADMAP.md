# ROADMAP

当前阶段：v0.1 首次抽取（抽取与编译验证已完成，真机验证待执行）。

## 已完成（实现并验证）

- 公开接口 `cadl::IAudioCapture` / `cadl::IAudioPlayback` + 工厂，
  编译期后端选择（`CADL_AUDIO_BACKEND`，stub/真实后端互斥断言）。
- 三端后端抽取：iOS AVAudioEngine、Android OpenSL ES 采集、HMOS OHAudio。
- 新增 Android OpenSL ES 播放后端（OpenSLAudioRender，ring buffer +
  callback drain 生命周期）。
- host 单元测试 27/27 通过（含 ASan 变体）：stub 生命周期、
  FineAudioBuffer 切帧、PCM dump writer、playback 对称测试。
- 三端最小可运行示例 App（loopback / RMS 电平 / PCM dump / 440Hz tone，
  共用 samples/common/sample_engine）：
  - Android `assembleDebug` 通过，nm 验证 OpenSL 符号在、Stub 无泄漏
  - iOS xcodebuild（iOS Simulator，免签名）通过
  - HMOS `assembleHap` 通过，hap 内含 libcadlsample.so
- 文档（架构/接入/API/设计决策/FAQ/真机验收模板）与 GitHub Actions
  workflows（host-tests/lint/android-build/ios-build）就位。

## 进行中 / 待办

- **v0.1.1 回调生命周期修复（已知问题，待实现）**：
  - iOS AVAudioEngine capture tap / render block 当前捕获 raw `this`，`stop()` /
    `destroy()` 未等待已进入回调 drain；需补充回调存活计数、停止后的 drain
    等待，并保证对象释放前不再访问实例状态。
  - HMOS OHAudio capture / render 当前以 raw `this` 注册 `userData`，
    `Release` 前未建立回调 drain 保障；需按 Android OpenSL 的
    `activeCallbacks_` / `callbacksDrained_` / `stopDeferred_` 生命周期语义补齐。
  - iOS / HMOS capture 当前会在 `bufferMutex_` 内同步触发宿主 `OnCaptured`；
    需调整为锁外回调，避免回调内调用 `stop()` 时的锁重入死锁。
  - 本项不阻塞 v0.1 源码首次提交；在修复完成并完成对应真机回归前，
    不得将三端库标记为可真机交付或发布。
- **真机验收（人工 gate，未完成）**：三端真机按
  docs/device-verification.md checklist 执行并记录；HMOS 需 DevEco 签名后
  hdc 安装。CI 编译绿不等于真机验证。
- 首次 push 到 GitHub 后确认四个 workflow 实际运行结果。
- v0.2：OpenSL capture/render 共享 engine；AAudio 播放后端；iOS
  interruption / route-change 处理；AVAudioSession 配置参数化
  （当前库内硬编码 PlayAndRecord）。
- v0.3：C ABI；CocoaPods / AAR 分发；Doxygen 站点；Windows / macOS host
  真实后端（WASAPI / CoreAudio）。
- 帧长可配置（当前 10 ms 为回调粒度契约）。

## 显式非目标

- RTC 信令 / 媒体传输
- 3A / APM 音频处理算法
- 编解码

## 阻塞

- 无外部阻塞。v0.1.1 回调生命周期修复为已知代码风险，见「进行中 / 待办」；
  它不阻塞首次源码提交，但阻塞真机交付／发布结论。

## 最近验证（2026-08-15，macOS host）

- `scripts/run_host_tests.sh`：27/27 通过；`--asan` 变体 27/27 通过。
- Android：gradle 8.11.1 + AGP 8.9.0 + NDK 28.2 assembleDebug 成功；
  llvm-nm 确认 `cadl::OpenSLAudioRender` 18 符号、`StubAudio` 0 符号。
- iOS：Xcode 16.4，iOS Simulator arm64 Debug 构建成功。
- HMOS：DevEco hvigorw assembleHap 成功，产物
  entry-default-unsigned.hap 含 libs/arm64-v8a/libcadlsample.so。
- 遗留：真机验收未执行；scripts/rename_namespace.sh 保留旧 namespace
  字样属迁移脚本本体，为已知且唯一例外。

## 最近静态审计（2026-08-18）

- 首次提交候选包含 110 个版本控制文件；构建产物、local.properties、签名配置、
  `.env*` 与预构建二进制均已由 `.gitignore` 排除，未发现应排除文件进入候选范围。
- 发现 iOS / HMOS capture、render 的回调 drain 缺失，以及 capture 在锁内调用
  宿主回调的问题；已登记为 v0.1.1 修复项。本次仅静态审计，未运行新增构建或测试。
