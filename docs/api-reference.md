# API reference

Namespace `cadl`, headers under `include/cadl/`.

## IAudioCapture (`cadl/audio_capture.h`)

```cpp
class IAudioCapture {
public:
  using OnCaptured = std::function<void(const void *data, int length)>;

  virtual bool init() = 0;
  virtual void destroy() = 0;
  virtual bool start(int sampleRate, int channels) = 0;
  virtual void stop() = 0;
  virtual bool isCapturing() const = 0;
};

IAudioCapture *createAudioCapture(
    IAudioCapture::OnCaptured onCaptured,
    RawPcmDebugDumpManagerPtr dumpManager = nullptr);
```

Lifecycle: `init()` -> `start(rate, ch)` -> `stop()` -> `destroy()`;
`delete` the object after `destroy()`. `start()` may be called again after
`stop()`.

- `init()` prepares backend state; returns false on failure.
- `start(sampleRate, channels)` begins capture. Supported channel counts:
  1 or 2. Returns true if already capturing.
- `OnCaptured` receives S16LE interleaved frames of **10 ms** each. The
  `data` pointer is valid only during the callback; copy if you need to keep
  it. Callbacks run on a platform audio thread.
- `dumpManager` (optional): when enabled, captured PCM is also written to
  timestamped `.pcm` files. Intended for debugging, not production use.

## IAudioPlayback (`cadl/audio_playback.h`)

```cpp
class IAudioPlayback {
public:
  virtual bool init() = 0;
  virtual void destroy() = 0;
  virtual bool start(int sampleRate, int channels) = 0;
  virtual void stop() = 0;
  virtual bool isPlaying() const = 0;
  virtual void write(const void *data, int length) = 0;
};

IAudioPlayback *createAudioPlayback();
```

Same lifecycle as capture. `write()` accepts S16LE interleaved PCM of any
length; data is buffered in an internal ring (100 ms at 48 kHz stereo).
When the ring overflows, the **oldest** data is dropped. When the render
callback runs out of data it emits silence — `write()` never blocks.

## RawPcmDebugDumpManager (`cadl/raw_pcm_debug_writer.h`)

```cpp
class RawPcmDebugDumpManager {
public:
  void configure(bool enabled, const std::string &dumpDir);
  bool write(const std::string &fileStem, const void *data, int length);
};
using RawPcmDebugDumpManagerPtr = std::shared_ptr<RawPcmDebugDumpManager>;
```

One manager per capture instance. `configure(true, dir)` starts writing
`<stem>_sr<rate>_ch<channels>_input_<timestamp>.pcm` files under `dir`;
`configure(false, ...)` stops and closes files. Thread-safe.

## FineAudioBuffer (internal, `src/core/fine_audio_buffer.h`)

Splits/accumulates arbitrary-size PCM into 10 ms frames. Used by capture
backends; documented here because it defines the 10 ms delivery contract.
