#include <napi/native_api.h>

#include <memory>
#include <mutex>
#include <string>

#include "samples/common/sample_engine.h"

namespace {

constexpr int kSampleRate = 48000;
constexpr int kChannels = 1;

std::mutex gMutex;
std::unique_ptr<cadl::sample::SampleEngine> gEngine;
std::string gLastStatus = "idle";

void ReportStatus(const std::string &message) {
  std::lock_guard<std::mutex> lock(gMutex);
  gLastStatus = message;
}

cadl::sample::SampleEngine *Engine() {
  if (!gEngine) {
    cadl::sample::SampleEngine::Callbacks callbacks;
    callbacks.onLevel = nullptr;
    callbacks.onStatus = [](const std::string &message) { ReportStatus(message); };
    gEngine = std::make_unique<cadl::sample::SampleEngine>(std::move(callbacks));
  }
  return gEngine.get();
}

bool GetBoolArg(napi_env env, napi_callback_info info, bool defaultValue) {
  size_t argc = 1;
  napi_value argv[1] = {nullptr};
  napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
  if (argc < 1) {
    return defaultValue;
  }
  bool value = defaultValue;
  napi_get_value_bool(env, argv[0], &value);
  return value;
}

std::string GetStringArg(napi_env env, napi_callback_info info) {
  size_t argc = 1;
  napi_value argv[1] = {nullptr};
  napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
  if (argc < 1) {
    return "";
  }
  size_t length = 0;
  napi_get_value_string_utf8(env, argv[0], nullptr, 0, &length);
  std::string result(length, '\0');
  napi_get_value_string_utf8(env, argv[0], result.data(), length + 1, &length);
  return result;
}

napi_value StartLoopback(napi_env env, napi_callback_info info) {
  const std::string dumpDir = GetStringArg(env, info);
  std::lock_guard<std::mutex> lock(gMutex);
  const bool started = Engine()->startLoopback(kSampleRate, kChannels, dumpDir);
  napi_value result = nullptr;
  napi_get_boolean(env, started, &result);
  return result;
}

napi_value StopLoopback(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  Engine()->stopLoopback();
  return nullptr;
}

napi_value StartTone(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  const bool started = Engine()->startTone(kSampleRate, kChannels);
  napi_value result = nullptr;
  napi_get_boolean(env, started, &result);
  return result;
}

napi_value StopTone(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  Engine()->stopTone();
  return nullptr;
}

napi_value SetDumpEnabled(napi_env env, napi_callback_info info) {
  const bool enabled = GetBoolArg(env, info, false);
  std::lock_guard<std::mutex> lock(gMutex);
  Engine()->setDumpEnabled(enabled);
  return nullptr;
}

napi_value IsLoopbackActive(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  napi_value result = nullptr;
  napi_get_boolean(env, Engine()->isLoopbackActive(), &result);
  return result;
}

napi_value IsToneActive(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  napi_value result = nullptr;
  napi_get_boolean(env, Engine()->isToneActive(), &result);
  return result;
}

napi_value GetLevel(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  napi_value result = nullptr;
  napi_create_double(env, Engine()->currentLevel(), &result);
  return result;
}

napi_value GetStatus(napi_env env, napi_callback_info) {
  std::lock_guard<std::mutex> lock(gMutex);
  napi_value result = nullptr;
  napi_create_string_utf8(env, gLastStatus.c_str(), gLastStatus.size(), &result);
  return result;
}

napi_value Init(napi_env env, napi_value exports) {
  napi_property_descriptor properties[] = {
      {"startLoopback", nullptr, StartLoopback, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"stopLoopback", nullptr, StopLoopback, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"startTone", nullptr, StartTone, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"stopTone", nullptr, StopTone, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"setDumpEnabled", nullptr, SetDumpEnabled, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"isLoopbackActive", nullptr, IsLoopbackActive, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"isToneActive", nullptr, IsToneActive, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"getLevel", nullptr, GetLevel, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"getStatus", nullptr, GetStatus, nullptr, nullptr, nullptr, napi_default, nullptr},
  };
  napi_define_properties(env, exports, sizeof(properties) / sizeof(properties[0]), properties);
  return exports;
}

napi_module gModule = {
    .nm_register_func = Init,
    .nm_modname = "cadlsample",
};

}  // namespace

extern "C" __attribute__((constructor)) void RegisterCadlSampleModule() { napi_module_register(&gModule); }
