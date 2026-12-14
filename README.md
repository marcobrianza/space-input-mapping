# Space Input Mapping

Turn a Kinect depth camera into spatial MQTT controls for interactive installations, performances and teaching.

**Current release: 1.3.0 · macOS 15+ · Apple Silicon**

[**Download the ready-to-run Mac app**](https://github.com/marcobrianza/space-input-mapping/releases/latest) · [User guide and release history](docs/user-guide.md) · [Build on macOS](docs/build-macos.md) · [Windows porting guide](docs/windows-porting.md)

## What it does

- **Rectangle / Circle:** presence as 0 or 1, using depth range and percentage coverage.
- **Axis rectangle:** position along a corridor, normalized 0–1.
- **XY rectangle:** one filtered XY centroid in a rectangular region.
- **Blob tracking:** multiple connected objects in a region, each with its own ID and filtered XY position; configurable minimum size in native depth pixels.
- Graphical drawing, naming and moving of regions; Near/Far distance settings and automatic saving.
- Depth, RGB, Mix and Split views. Yellow/green contributing pixels, position markers and missing-depth zebra.
- MQTT server, port, optional username/password and topic root. Port 8883 enables verified TLS.
- Automatic camera startup, serial-based device selection and Kinect 1 motor tilt controls.

Built in C++ with **openFrameworks**, **libfreenect / ofxKinect**, **libfreenect2** and **libmosquitto**. Kinect 2 depth decoding uses GPU/OpenCL. One camera is used at a time.

## Hardware and installation

| Sensor | Required connection |
| --- | --- |
| Kinect 1 / Xbox 360 | Kinect power supply with USB adapter; USB 2 is sufficient |
| Kinect 2 / Xbox One / Kinect for Windows v2 | Kinect 2 power/USB adapter and a working **USB 3** connection |

Azure Kinect, ordinary webcams and simultaneous multi-camera capture are not supported in this release. Intel Macs and Windows binaries are not provided.

1. Download `space_input_mapping_v1.3.0_macos_arm64.zip` from [Releases](https://github.com/marcobrianza/space-input-mapping/releases/latest).
2. Extract it and copy `space_input_mapping.app` into Applications.
3. Connect power and USB, then open the app. A single connected Kinect starts in **Depth**. With several, the last selected serial is restored; otherwise choose a device in **Sensor Settings (K)**.
4. Open **MQTT Settings (P)** and configure your broker and topic root. The public package starts with `localhost:1883`, no credentials and root `space/input/`; **no broker is bundled**. A broker connection is not required to view/edit depth regions.
5. Draw a region, adjust Near/Far to exclude the background and tune its coverage or minimum blob size. Press **H** for Help.

No Xcode, Homebrew or extra libraries are needed to run the Mac download. The app has an ad-hoc signature, **not** an Apple Developer ID signature or notarization. If macOS blocks it, use the app-specific **Open Anyway** option in System Settings → Privacy & Security, if available. Do not disable system security globally.

Kinect 1 and Kinect 2 have been used on Apple Silicon; a previous build also ran on a Mac mini M1. Compatibility with every adapter, USB controller and future macOS version is not guaranteed. If the camera is absent from macOS System Information → USB, check power, adapter and cable first. A USB 3 hub can still negotiate at USB 2 speed.

## MQTT messages

With topic root `space/input` and an area named `stage`:

| Area | Topic | Example payload |
| --- | --- | --- |
| Rectangle / Circle | `space/input/stage` | `1` |
| Axis rectangle | `space/input/stage/active` | `1` |
| Axis rectangle | `space/input/stage/position` | `0.375` |
| XY rectangle | `space/input/stage/active` | `1` |
| XY rectangle | `space/input/stage/position` | `0.250 0.750` |
| Blob tracking | `space/input/stage/1730000000001` | `0.250 0.750` |

XY is normalized to the region: left/top = 0, right/bottom = 1. Payload numbers are separated by a space. Subscribe to `space/input/stage/+` for all blobs in a Blob region.

Position output uses 90% previous + 10% new at each depth frame and a maximum publication rate of 20 Hz. Messages are QoS 1, non-retained and sent when rounded values change. Blob disappearance sends no removal/zero message. **A stationary blob also stops publishing unchanged coordinates**; receivers using a timeout should account for this. A short missed detection can retain its ID for 250 ms. Touching objects merge, and crossing/splitting may change IDs; this is connected-component tracking, not person identification.

**1.3 migration:** blob topics changed from `root/area/blob/ID/position` to `root/area/ID`. Other area topics did not change.

## Settings

The installed app saves `areas.json`, `mqtt.json` and the driver log in:

```text
~/Library/Application Support/Space Input Mapping/
```

Use **MQTT Settings → Open settings folder**. Quit before editing JSON manually. Existing settings survive updates and override the clean first-launch defaults in this download. MQTT passwords are saved locally; do not attach your settings file to a public issue. The public repository/release does not include personal regions, device serials or credentials.

## Build and contribute

The tested build is **macOS / Apple Silicon / Xcode**. See [build instructions](docs/build-macos.md); dependencies are downloaded separately rather than committed as compiled libraries. The modified Kinect 1 addon and its C sources are included under `third_party/ofxKinect`.

**Windows help wanted:** the application is not currently a turnkey Windows build. [The porting guide](docs/windows-porting.md) lists dependencies, macOS-specific code and a proposed validation checklist. Contributions from someone with a Windows PC and Kinect are welcome. Please do not describe an untested Windows build as supported.

Run the dependency-free tracker tests with:

```sh
c++ -std=c++17 tests/blob-tracking.cpp -o /tmp/blob-tracking && /tmp/blob-tracking
c++ -std=c++17 tests/device-choice.cpp -o /tmp/device-choice && /tmp/device-choice
```

The local MQTT integration test is `python3 tests/check-mqtt-blobs.py` (requires Homebrew Mosquitto and uses port 18884). Test sources for area evaluation and TLS are included too.

## Release history

| Version | Main additions |
| --- | --- |
| **1.3.0** | Short blob topics `root/area/ID`; updated guide and release history |
| **1.2.0 build 2** | Multiple blobs per region, persistent runtime IDs, minimum pixel size, filtered XY output and visual feedback |
| **1.2.0 build 1** | Camera dropdown, remembered serial, automatic startup in Depth, Kinect 1 ±2° tilt |
| **1.1.0** | Kinect 1 capture and motor controls; resolution-aware detection |
| **1.0.0** | First numbered release: Kinect 2 GPU depth, graphical regions, Axis/XY, MQTT/TLS settings, English Help and portable Mac package |

See the [full release history](docs/user-guide.md#release-history) for build-level details.

## License and credits

Application code is available under the [MIT License](LICENSE). Third-party software retains its own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and the bundled license files. Kinect and Xbox are Microsoft trademarks. This is an independent project by **Marco Brianza**, not an official Microsoft product.
