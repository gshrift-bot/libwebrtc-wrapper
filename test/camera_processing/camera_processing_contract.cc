#include "camera_processing_slot.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <thread>

using namespace libwebrtc::camera_processing;
static void Require(bool value, const char* message) {
  if (!value) { std::fprintf(stderr, "%s\n", message); std::abort(); }
}
struct Context {
  std::atomic<int> owners{0};
  std::promise<void> entered, resume;
  bool wait = false;
};
static void Retain(void* pointer) { ++static_cast<Context*>(pointer)->owners; }
static void Release(void* pointer) { --static_cast<Context*>(pointer)->owners; }
static int Process(void* pointer, RTCMutableI420FrameV1* frame) {
  auto* context = static_cast<Context*>(pointer);
  if (context->wait) { context->entered.set_value(); context->resume.get_future().wait(); }
  frame->y[0] = 77;
  return 1;
}
static RTCCameraProcessorV1 Callback(Context& context) {
  return {sizeof(RTCCameraProcessorV1), &context, Retain, Release, Process};
}
int main() {
  auto* api = LibWebRTCCameraProcessingV1();
  Require(api->version == 1, "versioned ABI");
  int camera = 0, unknown = 0;
  auto slot = std::make_shared<Slot>();
  RegisterCapturer(&camera, slot);
  Require(!api->acquire_binding(&unknown), "unknown/remote/screen identity must be rejected");
  void* binding = api->acquire_binding(&camera);
  Require(binding != nullptr, "known camera binding");
  Context first, second;
  auto callback = Callback(first);
  auto generation = api->attach(binding, &callback);
  auto snapshot = slot->Snapshot();
  Require(first.owners == 1, "slot retains callback context");
  api->detach(binding, generation);
  Require(!slot->Snapshot() && first.owners == 1, "detach clears slot and retains in-flight owner");
  snapshot.reset();
  Require(first.owners == 0, "last in-flight snapshot releases owner");
  auto old = api->attach(binding, &callback);
  auto replacement = Callback(second);
  auto current = api->attach(binding, &replacement);
  api->detach(binding, old);
  Require(slot->Snapshot() && second.owners == 1, "stale detach must not clear replacement");
  api->detach(binding, current);

  first.wait = true;
  generation = api->attach(binding, &callback);
  uint8_t y[8] = {}, u[2] = {}, v[2] = {};
  RTCMutableI420FrameV1 frame{sizeof(RTCMutableI420FrameV1), 2, 2, 90, 123, y, u, v, 4, 2, 2};
  std::thread capture([&] { auto active = slot->Snapshot(); Require(active->Process(frame) == 1, "callback result"); });
  first.entered.get_future().wait();
  auto detached = std::async(std::launch::async, [&] { api->detach(binding, generation); });
  Require(detached.wait_for(std::chrono::seconds(1)) == std::future_status::ready,
          "detach must not block behind in-flight callback");
  Require(first.owners == 1, "busy callback owner survives detach");
  first.resume.set_value(); capture.join();
  Require(first.owners == 0 && y[0] == 77, "callback finishes safely after detach");
  FillBlack(frame);
  Require(y[0] == 16 && y[1] == 16 && y[4] == 16 && y[2] == 0 && u[0] == 128 && v[0] == 128,
          "safe black respects plane strides and padding");
  first.wait = false;
  generation = api->attach(binding, &callback);
  Require(generation != 0 && first.owners == 1, "camera can attach before disposal");
  UnregisterCapturer(&camera);
  Require(!api->acquire_binding(&camera), "disposed camera unavailable");
  Require(!slot->Snapshot() && first.owners == 0, "camera disposal clears callback despite live source");
  Require(api->attach(binding, &callback) == 0, "disposed camera rejects existing binding despite live source");
  slot.reset();
  Require(api->attach(binding, &callback) == 0, "binding after camera destruction is safe");
  api->detach(binding, generation); api->release_binding(binding);
  std::puts("camera_processing_contract: PASS");
}
