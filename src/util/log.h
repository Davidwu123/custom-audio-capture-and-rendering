#pragma once

/**
 * Unified C++ logging exit: Android -> logcat, HarmonyOS -> HiLog,
 * iOS -> os_log, other platforms (including host unit tests) -> stderr.
 *
 * Each .cpp defines a translation-unit-local tag, e.g.:
 *   namespace { constexpr char kLogTag[] = "CadlSample"; }
 *   CADL_LOGI(kLogTag, "round %d done", n);
 */

#if defined(__ANDROID__)
#include <android/log.h>
#elif defined(OHOS_PLATFORM)
#include <hilog/log.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#elif defined(__APPLE__)
#include <TargetConditionals.h>

#include <cstdio>
#if TARGET_OS_IPHONE
#include <os/log.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#endif
#else
#include <cstdio>
#endif

#if defined(__ANDROID__)

#define CADL_LOGD(tag, fmt, ...) __android_log_print(ANDROID_LOG_DEBUG, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGI(tag, fmt, ...) __android_log_print(ANDROID_LOG_INFO, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGW(tag, fmt, ...) __android_log_print(ANDROID_LOG_WARN, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGE(tag, fmt, ...) __android_log_print(ANDROID_LOG_ERROR, (tag), (fmt), ##__VA_ARGS__)

#elif defined(OHOS_PLATFORM)

namespace cadl {
namespace log {
namespace internal {

constexpr unsigned int kHmosLogDomain = 0xCA01;

// HiLog format strings need privacy specifiers such as "%{public}s".
// Keep CADL_LOG* call sites printf-compatible by formatting first, then
// passing one public message string into OH_LOG_Print.
inline void PrintHmosMessage(LogLevel level, const char *tag, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);

  char stackBuffer[1024];
  va_list argsCopy;
  va_copy(argsCopy, args);
  const int required = std::vsnprintf(stackBuffer, sizeof(stackBuffer), fmt, argsCopy);
  va_end(argsCopy);

  if (required < 0) {
    va_end(args);
    OH_LOG_Print(LOG_APP, LOG_ERROR, kHmosLogDomain, tag, "%{public}s", "failed to format cadl log message");
    return;
  }

  if (static_cast<size_t>(required) < sizeof(stackBuffer)) {
    va_end(args);
    OH_LOG_Print(LOG_APP, level, kHmosLogDomain, tag, "%{public}s", stackBuffer);
    return;
  }

  std::string heapBuffer(static_cast<size_t>(required) + 1U, '\0');
  std::vsnprintf(&heapBuffer[0], heapBuffer.size(), fmt, args);
  va_end(args);
  OH_LOG_Print(LOG_APP, level, kHmosLogDomain, tag, "%{public}s", heapBuffer.c_str());
}

}  // namespace internal
}  // namespace log
}  // namespace cadl

#define CADL_LOGD(tag, fmt, ...) cadl::log::internal::PrintHmosMessage(LOG_DEBUG, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGI(tag, fmt, ...) cadl::log::internal::PrintHmosMessage(LOG_INFO, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGW(tag, fmt, ...) cadl::log::internal::PrintHmosMessage(LOG_WARN, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGE(tag, fmt, ...) cadl::log::internal::PrintHmosMessage(LOG_ERROR, (tag), (fmt), ##__VA_ARGS__)

#elif defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE

namespace cadl {
namespace log {
namespace internal {

// os_log format strings need privacy specifiers such as "%{public}s".
// Keep CADL_LOG* call sites printf-compatible by formatting first, then
// passing one public message string into os_log_with_type.
inline void PrintIosMessage(os_log_type_t type, const char *tag, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);

  char stackBuffer[1024];
  va_list argsCopy;
  va_copy(argsCopy, args);
  const int required = std::vsnprintf(stackBuffer, sizeof(stackBuffer), fmt, argsCopy);
  va_end(argsCopy);

  if (required < 0) {
    va_end(args);
    os_log_with_type(OS_LOG_DEFAULT, OS_LOG_TYPE_ERROR, "%{public}s", "failed to format cadl log message");
    return;
  }

  if (static_cast<size_t>(required) < sizeof(stackBuffer)) {
    va_end(args);
    os_log_with_type(OS_LOG_DEFAULT, type, "[%{public}s] %{public}s", tag, stackBuffer);
    return;
  }

  std::string heapBuffer(static_cast<size_t>(required) + 1U, '\0');
  std::vsnprintf(&heapBuffer[0], heapBuffer.size(), fmt, args);
  va_end(args);
  os_log_with_type(OS_LOG_DEFAULT, type, "[%{public}s] %{public}s", tag, heapBuffer.c_str());
}

}  // namespace internal
}  // namespace log
}  // namespace cadl

#define CADL_LOGD(tag, fmt, ...) cadl::log::internal::PrintIosMessage(OS_LOG_TYPE_DEBUG, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGI(tag, fmt, ...) cadl::log::internal::PrintIosMessage(OS_LOG_TYPE_INFO, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGW(tag, fmt, ...) cadl::log::internal::PrintIosMessage(OS_LOG_TYPE_DEFAULT, (tag), (fmt), ##__VA_ARGS__)
#define CADL_LOGE(tag, fmt, ...) cadl::log::internal::PrintIosMessage(OS_LOG_TYPE_ERROR, (tag), (fmt), ##__VA_ARGS__)

#else

#define CADL_LOGD(tag, fmt, ...) std::fprintf(stderr, "[D][%s] " fmt "\n", (tag), ##__VA_ARGS__)
#define CADL_LOGI(tag, fmt, ...) std::fprintf(stderr, "[%s] " fmt "\n", (tag), ##__VA_ARGS__)
#define CADL_LOGW(tag, fmt, ...) std::fprintf(stderr, "[W][%s] " fmt "\n", (tag), ##__VA_ARGS__)
#define CADL_LOGE(tag, fmt, ...) std::fprintf(stderr, "[E][%s] " fmt "\n", (tag), ##__VA_ARGS__)

#endif
#else

#define CADL_LOGD(tag, fmt, ...) std::fprintf(stderr, "[D][%s] " fmt "\n", (tag), ##__VA_ARGS__)
#define CADL_LOGI(tag, fmt, ...) std::fprintf(stderr, "[%s] " fmt "\n", (tag), ##__VA_ARGS__)
#define CADL_LOGW(tag, fmt, ...) std::fprintf(stderr, "[W][%s] " fmt "\n", (tag), ##__VA_ARGS__)
#define CADL_LOGE(tag, fmt, ...) std::fprintf(stderr, "[E][%s] " fmt "\n", (tag), ##__VA_ARGS__)

#endif
