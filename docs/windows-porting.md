# Windows porting guide — contributions welcome

**Status: not implemented or tested. No Windows executable is included.** The current repository contains the working macOS/Xcode project. Recompiling it unchanged on Windows will not work.

## Suggested starting point

1. Install the matching openFrameworks 0.12.1 Visual Studio distribution and supported Visual Studio toolchain; generate a Windows project containing `gpu/src`.
2. Build [libfreenect2](https://github.com/OpenKinect/libfreenect2) for Kinect 2 following its Windows instructions. The macOS source selects `OpenCLPacketPipeline` directly: enable that backend or implement a configurable Windows backend. Include the appropriate runtime DLLs.
3. Add the modified `third_party/ofxKinect` source or port its serial-enumeration changes into the Windows-compatible ofxKinect addon. Do not link the macOS ARM archives. Resolve Windows Kinect USB-driver requirements for each generation; avoid competing Microsoft/libusb capture stacks on the same device.
4. Build/link libmosquitto, its TLS dependencies and libusb for the same compiler/architecture. Kinect 2 also needs the driver's JPEG/backend dependencies. Follow upstream driver guidance for USB controller compatibility and installation.
5. Port the OS-specific parts below, then test with real hardware. A Mac build passing is not evidence that the Windows drivers work.

## Known macOS assumptions to replace

- `gpu/emptyExample.xcodeproj`, `gpu/Project.xcconfig`: Xcode frameworks, arm64, `/opt/homebrew`, dylib paths and openFrameworks macOS libraries.
- `gpu/src/ofApp.cpp`: `<spawn.h>`, `<sys/wait.h>`, `environ`, `posix_spawn` and `/usr/bin/open` in Open settings folder. Replace with a Windows folder-opening API.
- `gpu/src/ofApp.cpp`: Application Support location, executable/Resources defaults layout and bundled CA lookup. Choose an appropriate Windows user-data directory (for example under LocalAppData).
- `saveMqttSettings` uses POSIX `chmod`/owner permissions; adapt credential-file handling and include headers for Windows. Search for `chmod`, `sys/stat`, `spawn`, `waitpid`, `Application Support` and `/usr/bin/open`.
- `scripts/package-macos.py`: `otool`, `install_name_tool`, `lipo`, `codesign`, app bundles and `/etc/ssl/cert.pem`. Write a Windows packaging script with DLL resolution, CA bundle and notices.
- The supplied MQTT integration runner assumes Homebrew paths. Adapt it or run equivalent tests with Windows Mosquitto.

## Keep the wire format compatible

Rectangle/Circle: `root/name` → `0`/`1`. Axis/XY: `/active` and `/position`. Blob: `root/name/ID` → `X Y`. Coordinates are 0–1 and position values have three decimals. Preserve smoothing, update limits and the no-removal-message behavior unless explicitly versioning that protocol.

## First Windows validation report

Please include Windows version, CPU/GPU, USB controller, Kinect generation, toolchain/dependency revisions, selected depth backend and FPS. Test serial enumeration and reconnect, RGB/depth/Mix, region mapping, blob identity/merges/missed frames, MQTT/TLS and portable installation on a second Windows computer. Never publish credentials or personal settings in an issue.
