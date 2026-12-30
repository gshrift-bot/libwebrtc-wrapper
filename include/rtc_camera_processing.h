#ifndef LIB_WEBRTC_CAMERA_PROCESSING_V1_H_
#define LIB_WEBRTC_CAMERA_PROCESSING_V1_H_

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) && defined(LIB_WEBRTC_API_EXPORTS)
#define RTC_CAMERA_EXPORT __declspec(dllexport)
#elif defined(_WIN32)
#define RTC_CAMERA_EXPORT __declspec(dllimport)
#else
#define RTC_CAMERA_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RTCMutableI420FrameV1 {
  uint32_t size;
  int32_t width, height, rotation;
  int64_t timestamp_us;
  uint8_t *y, *u, *v;
  int32_t stride_y, stride_u, stride_v;
} RTCMutableI420FrameV1;

// Functions must not throw. Pixels belong to the DLL and are valid only during
// process on the synchronous camera capture thread. Metadata/pointers must not
// be changed. Zero means emit safe black. Processing is serialized per camera.
typedef struct RTCCameraProcessorV1 {
  uint32_t size;
  void* context;
  void (*retain)(void* context);
  void (*release)(void* context);
  int (*process)(void* context, RTCMutableI420FrameV1* frame);
} RTCCameraProcessorV1;

// Camera scope: all sibling tracks and preview from one capturer are processed.
// Caller keeps its callback module loaded until all retained contexts release.
// Binding is independent of track wrappers. Detach never waits for a callback;
// an in-flight processed frame may finish, retaining its context until return.
// Acquire requires a live owned RTCVideoCapturer reference. Calls to attach and
// detach may run concurrently. Release must not race any call; release_binding
// does not detach a processor.
// StopCapture or capturer destruction closes the slot permanently. Existing
// bindings then reject attach. A source may keep the underlying capturer alive.
// Attach affects subsequent callback snapshots, not a frame already in flight.
typedef struct RTCCameraProcessingApiV1 {
  uint32_t version, size;
  void* (*acquire_binding)(const void* rtc_video_capturer);
  uint64_t (*attach)(void* binding, const RTCCameraProcessorV1* processor);
  void (*detach)(void* binding, uint64_t generation);
  void (*release_binding)(void* binding);
} RTCCameraProcessingApiV1;

RTC_CAMERA_EXPORT const RTCCameraProcessingApiV1* LibWebRTCCameraProcessingV1(void);

#ifdef __cplusplus
}
#endif
#endif
