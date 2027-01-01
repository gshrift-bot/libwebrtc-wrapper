/*
 *  Copyright (c) 2013 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */
#ifndef INTERNAL_VIDEO_CAPTURER_H_
#define INTERNAL_VIDEO_CAPTURER_H_

#include <stddef.h>

#include <memory>

#include "api/video/video_frame.h"
#include "api/video/video_source_interface.h"
#include "media/base/video_adapter.h"
#include "media/base/video_broadcaster.h"
#include "modules/video_capture/video_capture.h"
#include "modules/video_capture/video_capture_factory.h"
#include "pc/video_track_source.h"
#include "common_video/include/video_frame_buffer_pool.h"
#include "src/camera_processing_slot.h"

namespace webrtc {
namespace internal {

class VideoCapturer : public webrtc::VideoSourceInterface<VideoFrame> {
 public:
  VideoCapturer();
  virtual ~VideoCapturer();

  virtual bool StartCapture() { return false; }

  virtual bool CaptureStarted() { return false; }

  virtual void StopCapture() {}

  std::shared_ptr<libwebrtc::camera_processing::Slot> processing_slot() const {
    return processing_slot_;
  }

  void AddOrUpdateSink(webrtc::VideoSinkInterface<VideoFrame>* sink,
                       const webrtc::VideoSinkWants& wants) override;
  void RemoveSink(webrtc::VideoSinkInterface<VideoFrame>* sink) override;

 protected:
  void OnFrame(const VideoFrame& frame);
  webrtc::VideoSinkWants GetSinkWants();

 private:
  void UpdateVideoAdapter();

  webrtc::VideoBroadcaster broadcaster_;
  webrtc::VideoAdapter video_adapter_;
  std::shared_ptr<libwebrtc::camera_processing::Slot> processing_slot_ =
      std::make_shared<libwebrtc::camera_processing::Slot>();
  std::mutex processing_mutex_;
  bool processing_pool_warning_logged_ = false;
  webrtc::VideoFrameBufferPool processing_buffers_{false, 4};
};
}  // namespace internal
}  // namespace webrtc

#endif  // INTERNAL_VIDEO_CAPTURER_H_
