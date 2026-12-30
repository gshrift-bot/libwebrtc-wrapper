/*
 *  Copyright (c) 2017 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "src/internal/video_capturer.h"

#include <algorithm>

#include "api/scoped_refptr.h"
#include "api/video/i420_buffer.h"
#include "api/video/video_frame_buffer.h"
#include "api/video/video_rotation.h"
#include "rtc_base/logging.h"

namespace webrtc {
namespace internal {
VideoCapturer::VideoCapturer() = default;
VideoCapturer::~VideoCapturer() = default;

void VideoCapturer::OnFrame(const VideoFrame& frame) {
  int cropped_width = 0;
  int cropped_height = 0;
  int out_width = 0;
  int out_height = 0;

  if (!video_adapter_.AdaptFrameResolution(
          frame.width(), frame.height(), frame.timestamp_us() * 1000,
          &cropped_width, &cropped_height, &out_width, &out_height)) {
    // Drop frame in order to respect frame rate constraint.
    return;
  }

  auto processor = processing_slot_->Snapshot();
  if (processor) {
    std::lock_guard<std::mutex> lock(processing_mutex_);
    auto output = processing_buffers_.CreateI420Buffer(out_width, out_height);
    // Exhausted pool means drop. Never broadcast original pixels while attached.
    if (!output) {
      if (!processing_pool_warning_logged_) {
        processing_pool_warning_logged_ = true;
        RTC_LOG(LS_WARNING)
            << "Camera processing output pool exhausted; dropping frame";
      }
      return;
    }
    auto input = frame.video_frame_buffer()->ToI420();
    if (!input) return;
    output->ScaleFrom(*input);
    RTCMutableI420FrameV1 pixels = {
        sizeof(RTCMutableI420FrameV1), out_width, out_height,
        static_cast<int32_t>(frame.rotation()), frame.timestamp_us(),
        output->MutableDataY(), output->MutableDataU(), output->MutableDataV(),
        output->StrideY(), output->StrideU(), output->StrideV()};
    if (!processor->Process(pixels)) libwebrtc::camera_processing::FillBlack(pixels);
    VideoFrame processed(frame);
    processed.set_video_frame_buffer(output);
    // Processing may change pixels outside the camera's original update rect.
    processed.set_update_rect({0, 0, out_width, out_height});
    broadcaster_.OnFrame(processed);
    return;
  }

  if (out_height != frame.height() || out_width != frame.width()) {
    // Video adapter has requested a down-scale. Allocate a new buffer and
    // return scaled version.
    webrtc::scoped_refptr<I420Buffer> scaled_buffer =
        I420Buffer::Create(out_width, out_height);
    scaled_buffer->ScaleFrom(*frame.video_frame_buffer()->ToI420());
    broadcaster_.OnFrame(VideoFrame::Builder()
                             .set_video_frame_buffer(scaled_buffer)
                             .set_rotation(kVideoRotation_0)
                             .set_timestamp_us(frame.timestamp_us())
                             .set_id(frame.id())
                             .build());
  } else {
    // No adaptations needed, just return the frame as is.
    broadcaster_.OnFrame(frame);
  }
}

webrtc::VideoSinkWants VideoCapturer::GetSinkWants() {
  return broadcaster_.wants();
}

void VideoCapturer::AddOrUpdateSink(webrtc::VideoSinkInterface<VideoFrame>* sink,
                                    const webrtc::VideoSinkWants& wants) {
  broadcaster_.AddOrUpdateSink(sink, wants);
  UpdateVideoAdapter();
}

void VideoCapturer::RemoveSink(webrtc::VideoSinkInterface<VideoFrame>* sink) {
  broadcaster_.RemoveSink(sink);
  UpdateVideoAdapter();
}

void VideoCapturer::UpdateVideoAdapter() {
  webrtc::VideoSinkWants wants = broadcaster_.wants();

  if (0 < wants.resolutions.size()) {
    auto size = wants.resolutions.at(0);
    std::pair<int, int> target_aspect_ratiot(size.width, size.height);
    video_adapter_.OnOutputFormatRequest(
        target_aspect_ratiot, wants.max_pixel_count, wants.max_framerate_fps);
  } else {
    video_adapter_.OnSinkWants(wants);
  }
}

}  // namespace internal
}  // namespace webrtc
