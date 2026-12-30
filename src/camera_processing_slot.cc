#include "camera_processing_slot.h"
#include <cstring>
#include <map>
#include <new>

namespace libwebrtc {
namespace camera_processing {
namespace {
struct Registry {
  std::mutex mutex;
  std::map<const void*, std::weak_ptr<Slot>> capturers;
};
Registry& registry() { static Registry instance; return instance; }
struct Binding { std::weak_ptr<Slot> slot; };

void* Acquire(const void* capturer) {
  auto& state = registry();
  std::lock_guard<std::mutex> lock(state.mutex);
  auto found = state.capturers.find(capturer);
  if (found == state.capturers.end() || found->second.expired()) return nullptr;
  return new (std::nothrow) Binding{found->second};
}
uint64_t Attach(void* handle, const RTCCameraProcessorV1* callback) {
  if (!handle || !callback || callback->size != sizeof(RTCCameraProcessorV1)
      || !callback->process || !callback->retain || !callback->release) return 0;
  auto slot = static_cast<Binding*>(handle)->slot.lock();
  return slot ? slot->Attach(*callback) : 0;
}
void Detach(void* handle, uint64_t generation) {
  if (!handle) return;
  auto slot = static_cast<Binding*>(handle)->slot.lock();
  if (slot) slot->Detach(generation);
}
void Release(void* handle) { delete static_cast<Binding*>(handle); }
}  // namespace

CallbackOwner::CallbackOwner(const RTCCameraProcessorV1& callback) : callback_(callback) {
  callback_.retain(callback_.context);
}
CallbackOwner::~CallbackOwner() { callback_.release(callback_.context); }
int CallbackOwner::Process(RTCMutableI420FrameV1 frame) const {
  return callback_.process(callback_.context, &frame);
}

uint64_t Slot::Attach(const RTCCameraProcessorV1& callback) {
  auto next = std::make_shared<CallbackOwner>(callback);
  std::shared_ptr<CallbackOwner> previous;
  uint64_t generation;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (closed_) return 0;
    previous.swap(callback_);
    callback_ = std::move(next);
    generation = ++generation_;
  }
  return generation;
}
void Slot::Detach(uint64_t generation) {
  std::shared_ptr<CallbackOwner> previous;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (generation == generation_) previous.swap(callback_);
  }
}
void Slot::Close() {
  std::shared_ptr<CallbackOwner> previous;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    closed_ = true;
    ++generation_;
    previous.swap(callback_);
  }
}
std::shared_ptr<CallbackOwner> Slot::Snapshot() {
  std::lock_guard<std::mutex> lock(mutex_);
  return callback_;
}
void RegisterCapturer(const void* capturer, const std::shared_ptr<Slot>& slot) {
  auto& state = registry();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.capturers[capturer] = slot;
}
void UnregisterCapturer(const void* capturer) {
  auto& state = registry();
  std::shared_ptr<Slot> slot;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    auto found = state.capturers.find(capturer);
    if (found == state.capturers.end()) return;
    slot = found->second.lock();
    state.capturers.erase(found);
  }
  if (slot) slot->Close();
}
void FillBlack(const RTCMutableI420FrameV1& frame) {
  for (int y = 0; y < frame.height; ++y) std::memset(frame.y + y * frame.stride_y, 16, frame.width);
  for (int y = 0; y < (frame.height + 1) / 2; ++y) {
    std::memset(frame.u + y * frame.stride_u, 128, (frame.width + 1) / 2);
    std::memset(frame.v + y * frame.stride_v, 128, (frame.width + 1) / 2);
  }
}
}  // namespace camera_processing
}  // namespace libwebrtc

extern "C" RTC_CAMERA_EXPORT const RTCCameraProcessingApiV1* LibWebRTCCameraProcessingV1() {
  using namespace libwebrtc::camera_processing;
  static const RTCCameraProcessingApiV1 api = {1, sizeof(RTCCameraProcessingApiV1), Acquire, Attach, Detach, Release};
  return &api;
}
