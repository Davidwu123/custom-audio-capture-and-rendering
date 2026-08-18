# custom-audio-capture-and-rendering 仓库规则

跨平台音频设备层（cadl）：iOS / Android / HarmonyOS 三端用同一套 C++ API 完成
麦克风采集与扬声器播放。本仓库只维护这个设备层及其示例。

## 架构决策（已锁定，改动需先讨论）

1. **纯设备层**：不含 RTC SDK 代码、不含 APM/3A 算法、不含编解码。
2. **三端 C++ 对称**：采集与播放在三端均为 C++ 实现（Android 播放为 OpenSL ES，
   不使用 Kotlin AudioTrack 路径）。
3. **每端一个最小可运行示例 App**（samples/ 下），演示 loopback / 电平 / PCM dump / tone。
4. **零预构建二进制**：仓库不提交任何 .so / .a / .xcframework / aar / hap 产物。

## 目录地图

```
include/cadl/     公开头文件，唯一对外 API：audio_capture.h / audio_playback.h /
                  raw_pcm_debug_writer.h
src/core/         平台无关实现：fine_audio_buffer、host stub
src/util/         内部工具：log.h、path_util、raw_pcm_debug_writer.cpp
src/platform/     ios / android / hmos 后端实现
tests/            GoogleTest 单元测试（host）
samples/          ios / android / hmos 最小示例 App
docs/             架构、接入、验收文档
scripts/          run_host_tests.sh 等
cmake/            CadlAudioBackend.cmake 后端选择与守卫
```

## 约定

- namespace 一律 `cadl`；日志宏一律 `CADL_LOGD/I/W/E`（src/util/log.h 统一出口）。
- 数据格式契约：S16LE PCM，回调按 10 ms 帧交付（FineAudioBuffer），不做延迟优化承诺。
- 平台后端由 `CADL_AUDIO_BACKEND`（AUTO|STUB|IOS|OPENSL|OHAUDIO）在 configure 期选择，
  stub 与真实后端互斥，由 cmake/CadlAudioBackend.cmake 断言。
- public 头只出现在 include/cadl/；内部头（core/util/platform）不得被 public 头 include。
- 回调不得在锁内触发；stop/destroy 必须等平台回调 drain 完成再销毁对象
  （OpenSL drain 三件套：activeCallbacks_ / callbacksDrained_ / stopDeferred_）。
- 权限（麦克风）由宿主 App 负责申请，库不查询、不申请权限。

## 构建与验证

- host UT（开发回归入口）：`./scripts/run_host_tests.sh`（等价 cmake + ctest，
  支持 `--asan` / `--coverage`）。
- Android 编译门禁：`cd samples/android && ./gradlew assembleDebug`。
- iOS：`samples/ios/scripts/build-lib.sh` 产出 libcadl.a 后 xcodebuild。
- HMOS：DevEco/hvigor 本地构建（无 CI）。
- 改代码后必须跑 host UT；涉及平台后端时补对应平台编译门禁。
- 真机验收记录进 docs/device-verification.md；CI 绿不等于真机验证。

## 禁止事项

- 不引入任何 RTC / APM SDK 的头文件或二进制。
- 不在库内做权限申请、AVAudioSession/AudioSession 策略之外的音频路由决策。
- 不改 10 ms / S16LE 数据契约，除非走 ROADMAP 讨论。
- 不提交构建产物、local.properties、签名配置、密钥。
- 不用注释掉报错或加绕过标记的方式让构建假通过。

## 文档维护

- README.md（英文）与 README.zh-CN.md（中文）内容同步，改一处必须同步另一处。
- 会变的进度写 ROADMAP.md；稳定说明写 docs/；同一事实只保留一个出处。
