#ifndef LIB_WEBRTC_CAMERA_PROCESSING_SLOT_H_
#define LIB_WEBRTC_CAMERA_PROCESSING_SLOT_H_

#include <memory>
#include <mutex>
#include "rtc_camera_processing.h"

namespace libwebrtc {
namespace camera_processing {

class CallbackOwner {
 public:
  explicit CallbackOwner(const RTCCameraProcessorV1& callback);
  ~CallbackOwner();
  int Process(RTCMutableI420FrameV1 frame) const;
 private:
  RTCCameraProcessorV1 callback_;
};

class Slot {
 public:
  uint64_t Attach(const RTCCameraProcessorV1& callback);
  void Detach(uint64_t generation);
  void Close();
  std::shared_ptr<CallbackOwner> Snapshot();
 private:
  std::mutex mutex_;
  uint64_t generation_ = 0;
  bool closed_ = false;
  std::shared_ptr<CallbackOwner> callback_;
};

template <typename Capturer>
void StopCaptureAndClose(Capturer& capturer) {
  // Frames delivered while the camera stops must still pass through processing.
  capturer.StopCapture();
  capturer.processing_slot()->Close();
}

void RegisterCapturer(const void* capturer, const std::shared_ptr<Slot>& slot);
void UnregisterCapturer(const void* capturer);
void FillBlack(const RTCMutableI420FrameV1& frame);

}  // namespace camera_processing
}  // namespace libwebrtc
#endif
