# Host unit tests

Run these commands from the MPP repository root (the directory containing
`kernel/`, `middleware/` and `unit_test/`). No board, firmware image or private
RTL source is required.

## Middleware tests

Requirements: Bash, a C compiler, a C++17 compiler, `ar`, pthreads and GoogleTest.

```sh
./unit_test/compile_run.sh
```

The script locates GoogleTest or downloads it from its public upstream repository
if unavailable. To use an existing installation without downloading, set
`GTEST_ROOT` to the directory containing `src/gtest-all.cc` and `include/gtest/`.
`CC`, `CXX`, `AR`, `BUILD_DIR`, `DEPS_DIR` and `SRC_ROOT` can also be overridden.
The default source directory is `middleware/src`; build/dependency files go under
`${TMPDIR:-/tmp}/mpp_middleware_unit_test`. The build directory is recreated on
runs, so use a dedicated directory when overriding `BUILD_DIR`.

The script builds and runs:

- `all_tests`: core media, RTSP server/pusher and API contract tests.
- `rtsp_client_tests`: a separate binary to avoid symbol clashes between client
  and server `LiveFrameSource` implementations.

Runnable source coverage includes:

- Ogg `bitwise.c`, `framing.c` and `libogg.c`.
- RTSP server `JpegFrameParser.cpp`, `LiveFrameSource.cpp`,
  `g711LiveFrameSource.cpp`, `h264LiveFrameSource.cpp` and
  `h265LiveFrameSource.cpp`.
- RTSP pusher `rtsp_pusher.cpp`, using a mocked backend.
- RTSP client `LiveFrameSource.cpp` and `g711LiveFrameSource.cpp`.

API contract checks cover `kdmedia/include/media.h`,
`rtsp_client/include/rtsp_client.h` and `rtsp_server/include/rtsp_server.h`.
The runtime tests use mocks where device or network services are required;
passing them does not validate a real camera, encoder or RTSP connection.
Integration placeholders in `tests/test_integration_scaffold.cpp` are disabled
TODOs, not completed coverage. See [TEST_SUGGESTIONS.md](TEST_SUGGESTIONS.md).

## MP4 timing

Run this integration test from the MPP repository root. Set `FFMPEG_ROOT` to a
native build of the bundled FFmpeg sources, configured with MOV demuxing, MP4
muxing, the file protocol, H.264 decoding, and the H.264 Annex B and extradata
filters. The `ffmpeg` CLI used to generate the fixture may be a separate build.

```sh
ffmpeg -y -f lavfi -i testsrc2=s=320x240:r=10:d=1 -c:v libx264 -bf 2 /tmp/avsync-in.mp4
c++ -std=c++17 -Wno-deprecated-declarations -I"$FFMPEG_ROOT" \
    -Imiddleware/src/mp4_format/include unit_test/tests/test_mp4_timing.cc \
    middleware/src/mp4_format/src/mp4_format.cc \
    -L"$FFMPEG_ROOT/libavformat" -L"$FFMPEG_ROOT/libavcodec" -L"$FFMPEG_ROOT/libavutil" \
    -lavformat -lavcodec -lavutil -lm -lz -pthread -o /tmp/test_mp4_timing
/tmp/test_mp4_timing /tmp/avsync-in.mp4 /tmp/avsync-out.mp4
/tmp/test_mp4_timing /tmp/avsync-in.mp4 /tmp/avsync-frag.mp4 --fragmented
```

The test writes audio before the video headers, then checks the track offset,
reordered video PTS, and separate DTS by reading the muxed packets back.

For the RTSP shared clock, run:

```sh
c++ -std=c++17 -pthread -Imiddleware/src/rtsp_server \
    unit_test/tests/test_rtsp_media_clock.cc -o /tmp/test_rtsp_media_clock
/tmp/test_rtsp_media_clock
```

## Connector tests

Run with Python 3 and a host C compiler with AddressSanitizer and
UndefinedBehaviorSanitizer:

```sh
python3 -B unit_test/connector/test_hdmi_edid.py
python3 -B unit_test/connector/test_panel_video1_vporch.py
```

The EDID test builds the production parser and checks preferred and fallback
modes, pixel clock and sink limits, and invalid checksums. The porch test
checks the timing helper and fixed panel descriptors. These tests need only
published connector sources and headers; they do not validate HDMI hardware.

## Sensor bridge tests

Run with Python 3 and a host C compiler with AddressSanitizer and
UndefinedBehaviorSanitizer:

```sh
python3 -B unit_test/sensor/test_gmsl2_bridge.py
```

The script builds `unit_test/sensor/gmsl2/gmsl2_test.c` once per bridge
configuration (link order, automatic rate, no camera reset, UART and SPI
forwarding, CAM_IO0 pins, remote write delay). The test compiles the production `kernel/sensor/bridge`
sources unmodified against the stubs in `unit_test/sensor/gmsl2/stubs`,
with a mocked MAX9296A or MAX96716A receiver, two MAX96717 serializers and
an RT-Thread I2C bus (modeling RT-Thread's recursive bus mutex). It checks
register values against the Rev C defaults, preserved reserved bits,
register write order around the output DPLL reset, link selection, lock and
retry handling, serializer address reassignment, two-slot I2C address
translation, receiver CAM_IO0 pin setup and its order after the serializer,
settle delays, serializer loss and the mode bandwidth limit.
It does not validate GMSL2, I2C or CSI-2 signals on hardware.
