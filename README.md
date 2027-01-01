# libwebrtc-{windows,linux}-{amd64,x86,armv7,arm64}.{dll,so}

WebRTC C++ wrapper

A C++ binary wrapper for webrtc, mainly used for flutter-webrtc desktop (windows, linux, embedded) version release.

possible supported platforms
- [x] Windows (x86,x64)
- [x] Linux (x86,x64)
- [x] Embedded Linux (armv7, arm64)

## Optional camera processing (V1)

`include/rtc_camera_processing.h` exposes the additive C entry point
`LibWebRTCCameraProcessingV1`. Resolve this symbol dynamically and validate both
the API version and struct size before use. Existing C++ virtual interfaces are
unchanged. An older DLL without the symbol does not support processing.

Acquire a binding with a live, owned `RTCVideoCapturer*`. Attach supplies a
retained callback context and returns a generation; detach uses that generation
so an old owner cannot remove a replacement. Detach does not wait for an
in-flight callback. Keep the callback module loaded until every retained context
has been released, and detach before releasing the binding. Stop or destruction
closes the camera slot, including bindings whose underlying source is still
alive. Attach and detach may run concurrently; releasing a binding must not
race any call using it.

Processing runs synchronously on the camera capture thread, after FPS adaptation,
and affects all tracks and preview from that camera. The callback may only edit
the DLL-owned I420 pixels during the call. The original buffer is not modified;
frame metadata is preserved and the processed frame marks the whole image dirty.
A zero callback result emits black. Failure to acquire an output buffer drops
the frame and logs a warning once per capturer; the pool holds at most four
buffers at a fixed resolution. A callback
must not throw or retain plane pointers. No callback leaves the original camera
path active. Audio, screen capture, and encoded frame cryptors are separate paths.

The focused ownership/concurrency test needs no WebRTC source checkout:

```powershell
cmake -S test/camera_processing -B out/camera-processing -A x64
cmake --build out/camera-processing --config Release
ctest --test-dir out/camera-processing -C Release --output-on-failure
```

This test does not compile the VCM integration. A full GN build and real camera
acceptance are required before replacing a shipping DLL. To reproduce the
shipping Ostrean M144 engine, use WebRTC commit
`30d5e63ae91da483e06577b5c35ee91cc5e5c3db` and retain the existing capture-buffer
patch. Run the stock Windows build script only in a disposable build directory:
it performs force checkout and cleanup of its downloaded source tree.

## Note

Use the https://github.com/webrtc-sdk/webrtc.git branch m144_release to compile.

## Usage

### Create checkout dir

```bash
mkdir libwebrtc_build
cd libwebrtc_build
```

### Create .gclient

```bash
solutions = [
  {
    "name"        : 'src',
    "url"         : 'https://github.com/webrtc-sdk/webrtc.git@m144_release',
    "deps_file"   : 'DEPS',
    "managed"     : False,
    "custom_deps" : {
    },
    "custom_vars": {},
  },
]
target_os  = ['win']
```

### Synchronize source code

```bash
gclient sync
```

### Compile steps for libwebrtc

Confirm that it is currently in the `src`.

```bash
git clone https://github.com/webrtc-sdk/libwebrtc
```

### Apply audio custom source patch for m144_release.

```bash
git apply libwebrtc/patches/custom_audio_source_m144.patch 
```

### Modify webrtc's src/BUILD.gn file and add libwebrtc to group("default").

```patch
diff --git a/BUILD.gn b/BUILD.gn
index e60d7dd0bd..b9b6acab8b 100644
--- a/BUILD.gn
+++ b/BUILD.gn
@@ -29,7 +29,7 @@ if (!build_with_chromium) {
   # 'ninja default' and then 'ninja all', the second build should do no work.
   group("default") {
     testonly = true
-    deps = [ ":webrtc" ]
+    deps = [ ":webrtc","//libwebrtc", ]
     if (rtc_build_examples) {
       deps += [ "examples" ]
     }
```

## for Windows

Download and install the Visual Studio Community 2022

### GN
for windows only
```bash
set DEPOT_TOOLS_WIN_TOOLCHAIN=0
set GYP_MSVS_VERSION=2022
set GYP_GENERATORS=ninja,msvs-ninja
set GYP_MSVS_OVERRIDE_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\Community
cd src
gn gen out-debug/Windows-x64 --args="target_os=\"win\" target_cpu=\"x64\" is_component_build=false is_clang=true is_debug=true rtc_use_h264=true ffmpeg_branding=\"Chrome\" rtc_include_tests=false rtc_build_examples=false libwebrtc_desktop_capture=true" --ide=vs2022
```

### Compile for windows

```bash
ninja -C out-debug/Windows-x64 libwebrtc
```

## for Linux
you need back to step `Create .gclient`, and change `target_os  = ['win']` to `target_os  = ['linux']`, then run `gclient sync`
```bash
export ARCH=x64 # x86, x64, arm, arm64
gn gen out-debug/Linux-$ARCH --args="target_os=\"linux\" target_cpu=\"$ARCH\" is_debug=true rtc_include_tests=false rtc_use_h264=true ffmpeg_branding=\"Chrome\" is_component_build=false use_rtti=true use_custom_libcxx=false rtc_enable_protobuf=false"
```

### Compile for Linux

```bash
ninja -C out-debug/Linux-x64 libwebrtc
```


