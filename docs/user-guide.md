# Space Input Mapping 1.3.0

Space Input Mapping turns depth-camera regions into MQTT inputs for interactive installations. It is built in C++ with **openFrameworks**, **libfreenect2** and **libmosquitto**.

This release supports **Kinect v1 / Xbox 360** through ofxKinect/libfreenect, and **Kinect v2 / Xbox One / Kinect for Windows v2** through libfreenect2, on Apple Silicon Macs with macOS 15 or later. Azure Kinect is not supported. Each Kinect needs its appropriate power supply/USB adapter. Kinect 2 needs USB 3 and uses the GPU/OpenCL decoder; Kinect 1 uses its own libfreenect capture thread. Kinect 1 RGB and depth have been tested live at approximately 30 FPS, including areas and MQTT position output. Motor capability is detected, but physical motor movement has not yet been confirmed.

Public download defaults: broker `localhost:1883`, no credentials, root `space/input/`. Configure your own broker in MQTT Settings (P). Existing user settings are preserved. Examples below using `naba/kinect` work when that root is configured.

## Install and start

1. Extract the ZIP and copy `space_input_mapping.app` into Applications.
2. Connect Kinect power and USB 3. Quit other programs using the Kinect.
3. Open the app: a single connected Kinect starts automatically in **Depth**. With several devices, the last selected serial number is restored if present. Otherwise open **Sensor Settings (K)** and choose a camera from the device dropdown; choosing it starts capture immediately.
4. If no device appears, check power, USB 3 and the adapter, then scan again. To reconnect, press **0**, **1**, **2**, **3**, waiting for each operation to finish.

No Homebrew, Xcode or external libraries are required. The package has an ad-hoc local signature, not Developer ID/notarization. If macOS blocks it, use the application-specific **Open Anyway** option in System Settings → Privacy & Security, if available.

## Views and controls

| Key | Action |
| --- | --- |
| 1 / 2 | Scan / Open USB |
| 3 | Start or restart both streams and select Mix |
| C / D | Show RGB / Depth, keeping acquisition available for detection |
| M | Toggle Mix and Depth |
| 4 / 0 | Stop streams / Close USB |
| H | Help |
| K | Sensor Settings: device selection and Kinect 1 tilt |
| P | MQTT Settings |
| Q | Select and move areas |
| R / O | Draw Rectangle / Circle |
| L / X | Draw Axis rectangle / XY rectangle |
| B | Draw Blob tracking rectangle |
| S | Save areas |
| Delete or Backspace | Remove the selected area, except while editing text |
| Z | Toggle missing/out-of-range depth stripes |

The view and drawing tools also have buttons. Draw and edit in **Depth** or **Mix**; RGB alone is for viewing. Mix keeps depth geometry straight with a uniform scale and translation. RGB is an **approximate visual reference**, not pixel-perfect registration at all distances. Use the opacity slider to adjust the depth image in Mix.

While editing text, keys enter text instead of triggering camera or drawing shortcuts. In the area-name field, Enter/Tab saves and leaves editing; Escape cancels. In MQTT Settings, Tab selects the next field, Command-A selects its contents, Enter saves, Escape cancels. Clicking a settings field selects its text for replacement.

## Create and configure an area

Select a tool and drag in the image. Select an existing area from the image or the list. Use **Q** to move it.

- **Rectangle / Circle:** binary presence (0 or 1).
- **Axis rectangle:** a corridor with width. Position follows its A→B axis, from 0 to 1; movement across its width still contributes.
- **XY rectangle:** a rectangular region with two normalized coordinates. X increases left→right; Y increases top→bottom. This does not depend on which corner you draw first.

Edit **NAME / MQTT TOPIC** and press its adjacent **Save** button or Enter. Names are unique, up to 24 characters: lowercase letters, digits, `_` and `-`. New areas receive an `area<number>` name. Renaming changes the MQTT topic as well as the label.

### Distance and coverage

**Near** and **Far** define the accepted distance interval, in metres. Only valid depth pixels inside the area and inside that interval contribute. Set Far in front of the background to exclude a wall or floor when appropriate.

**Required coverage** is a percentage of the entire area's pixels, not a count of people. For example, 10% activates when at least one tenth of the area has valid depth within Near–Far. Invalid/missing pixels cannot contribute, but remain in the total area. Therefore 100% can be hard to reach even when a surface looks fully covered.

- **Yellow pixels:** contributing measurements, but the area's coverage is below its threshold.
- **Green pixels:** contributing measurements and the threshold is reached.
- **Purple stripes:** depth unavailable or outside the display range. They do not establish whether an object is too near or too far.
- **Red marker:** filtered position in an active Axis or XY area.

The activity border and MQTT `/active` have a short confirmation delay: 120 ms entering, 200 ms leaving. Pixel colours reflect the current coverage threshold immediately, so a brief difference from the border is possible. In overlapping areas, green feedback takes precedence.

The detector uses depth pixels, not person recognition. Any object in range can contribute. Axis/XY positions are the centroid of **all** contributing pixels; several people produce one combined position. Each new detected depth frame applies 90% previous filtered position + 10% new position. The first measurement initializes directly. With no detection, the last position is held.

## MQTT Settings

Click **MQTT Settings** at the top, or press **P**.

- **Server:** hostname or IP address only, without `mqtt://`, `mqtts://` or a path.
- **Port:** 1–65535. **1883** uses plain MQTT. **8883 automatically enables TLS**. Other ports use plain MQTT in this release.
- **Username / Password:** optional. Leave both blank for anonymous access. A password requires a username.
- **Topic root:** prefix placed before every area name. A trailing `/` is added automatically. Leave empty for topics starting directly with the area name. Wildcards `+` and `#` are not allowed in this publishing prefix.

Click **Save + Connect** to save and reconnect immediately. The MQTT status appears in the main window. TLS verifies the server certificate and hostname using bundled CA certificates; it does not bypass certificate errors. Custom/self-signed CAs and client certificates do not have a UI in this release.

Passwords are masked in the panel but stored as plain text in your personal `mqtt.json`, with file permissions limited to the current user. Keep that file private. Distribution defaults have empty credentials.

### Topics and messages

With root `naba/kinect/` and an area named `stage`:

| Area type | Topic | Example payload |
| --- | --- | --- |
| Rectangle / Circle | `naba/kinect/stage` | `1` or `0` |
| Axis rectangle | `naba/kinect/stage/active` | `1` or `0` |
| Axis rectangle | `naba/kinect/stage/position` | `0.375` |
| XY rectangle | `naba/kinect/stage/active` | `1` or `0` |
| XY rectangle | `naba/kinect/stage/position` | `0.250 0.750` |

XY values are **X then Y**, separated by one space, with three decimal places. Position topics are change-driven, limited to 20 publication batches per second. Unchanged rounded values are not resent. Use `/active` to decide whether a held position is currently valid. Messages use QoS 1 and are not retained. A rename deactivates the old binary or `/active` topic before publishing under the new name. Deleting an area also sends its inactive state while connected.

## Where settings are saved

Use **MQTT Settings → Open settings folder**. In the distributed app, active settings are outside the application bundle:

```text
~/Library/Application Support/Space Input Mapping/
    areas.json       Area geometry, names, thresholds and view settings
    mqtt.json        Server, port, credentials and topic root
    kinect-gpu.log   Kinect driver diagnostics
```

In Finder, **Go → Go to Folder…** also accepts that folder path. You do **not** need to open the application package to find active settings. The app contains only first-launch defaults in `Contents/Resources/defaults`; they are copied if the user's files do not yet exist. App updates preserve existing user files. The development copy may use its adjacent `gpu/bin/data` folder instead.

You can edit JSON manually: **quit the app first**, edit and save the file as valid JSON, then reopen the app. The running app does not watch for external edits. Back up your files before major changes. For example:

```json
{
  "host": "mqtt.example.com",
  "port": 8883,
  "username": "",
  "password": "",
  "topic_prefix": "installation/inputs/"
}
```

The technical dependency report is inside the app's Resources. It lists packaged libraries; it is **not** a settings file.

## Version and diagnostics

The title and top bar show version **1.3.0**, build **1**. When reporting an issue, include this version, Mac model/chip, exact macOS version, RGB/depth FPS and the exact error message. For Kinect problems, include `kinect-gpu.log` from the settings folder; do not share a `mqtt.json` containing credentials.

The previous portable build was reported working on a Mac mini M1, with approximately 37% CPU, 17% GPU and 233 MB memory in that user's setup. These are observations, not performance guarantees.

## Kinect 1 tilt motor

Open **Sensor Settings (K)**. With Kinect 1 connected and its motor detected, use **Up (+2°)**, **Down (-2°)**, **Level (0°)** or click the slider for an **absolute target angle**. This is tilt relative to the camera base, not an absolute height in the room. The UI limits requests to -27°…+27°. It displays both the requested target and the measured angle returned by the driver; mechanical accuracy is limited.

No stored motor angle is automatically applied on connect. Some adapters/models do not expose motor control. Kinect 2 has no tilt motor. Controls cannot move hardware when no supported motor is connected. Recheck all area placement after moving the camera.

Kinect 1 depth and colour are 640×480; Kinect 2 depth is 512×424 and colour 1920×1080. The app uses each sensor's native depth resolution. Mix is a fixed, approximate visual overlay; Kinect 1 uses matching 640×480 canvases without promising optical registration. Normalized areas and names are preserved when switching sensors, but placement, distance thresholds and coverage should be calibrated again for the new camera. Camera choice is saved in areas.json; existing 1.0 settings default to Kinect 2.

If the reported motor angle is outside the supported UI range, relative Up/Down commands ask you to choose an explicit absolute target instead of assuming the device is at 0°. A detected motor capability does not guarantee correct movement on every hardware revision.

Only one device is opened at a time. Sensor Settings provides a dropdown of connected Kinect 1 and Kinect 2 devices, including serial number and list index. **Refresh** stops capture, rescans and reconnects to the selected camera if it is still present. With one camera, that device is selected automatically. With several, the saved generation + serial identify the last choice. If the saved camera is absent, no different device is silently opened: choose from the menu. No camera connected means the app remains usable and asks you to connect and Refresh.

The last choice is saved in `areas.json` as `camera_generation` and `device_serial`. Depth is always the startup view, regardless of the previously selected view. Capture continues while changing views. Some Kinect 1 models expose empty, all-zero or duplicate serial numbers: the menu uses an index for explicit selection, but cannot reliably restore that identity across reconnects among multiple cameras. In that case the app asks you to choose again; one device still starts automatically.

The libfreenect tilt protocol converts degrees internally; that conversion does not establish the motor's effective mechanical step. The UI uses ±2° increments because 1° movements were not consistently noticeable on the tested unit. Absolute target selection remains available.


## Blob tracking

Choose **Blobs** or press **B**, then drag a rectangular tracking region in Depth or Mix. Set Near/Far in meters and **Minimum blob** in native depth pixels (slider: 1–10,000, JSON `min_blob_pixels`: up to the full frame). Coverage percentage is replaced by this minimum for Blob areas. Settings save automatically.

Each group of 8-connected valid depth pixels within the distance range is a blob. Small groups stay yellow; accepted groups turn green. Red markers show each filtered centroid and ID. Coordinates are relative to the rectangle: left/top = 0, right/bottom = 1.

MQTT example: `naba/kinect/stage/1730000000001`, payload `0.250 0.750`. Subscribe to `naba/kinect/stage/+`. Each blob has its own ID; messages are non-retained, sent when the filtered position changes at three decimals, at most 20 times per second. The position filter uses 90% previous + 10% current at each depth frame; the first position is immediate. No position, zero value or removal message is sent for missing blobs. Receivers must handle disappearance with their own timeout; an unchanged stationary blob also stops publishing.

IDs are associated one-to-one by nearest raw centroid within 20% of the region diagonal scale (Euclidean distance 0.2 in normalized XY). A missing track is remembered for 250 ms without publishing, allowing short gaps; after expiry a new appearance gets a new ID. IDs are runtime identifiers, not person identities. Touching objects merge; separation or crossing may change identities. Changing the region, changing sensor or stopping acquisition resets its tracks. Minimum pixels depend on the sensor resolution and object distance.


## Release history

### 1.3.0 — 2026-11-30
- Simplified **Blob tracking** topics to `root/area_name/ID`, with `X Y` payload. Removed the `/blob/` segment and `/position` suffix for blobs only.
- Subscribe to `root/area_name/+` for every blob in that region. Update existing receivers using the 1.2 build 2 topic format; the old blob topics are no longer published.
- Binary areas, Axis and XY rectangles retain their existing topics and behavior.
- Updated English in-app Help and this README, including release history.

### 1.2.0 build 2 — 2026-11-30
- Added **Blob tracking** rectangular regions with multiple simultaneous blobs, Near/Far depth range and minimum component size in native depth pixels.
- Independent runtime IDs and per-blob XY centroids; 90/10 position smoothing, change-driven MQTT output limited to 20 Hz.
- Missing blobs stop publishing; tracks can reconnect across gaps up to 250 ms. Small components are yellow, accepted components green, with red ID/position markers.
- Original blob topic format was `root/area_name/blob/ID/position` (superseded in 1.3.0).

### 1.2.0 build 1 — 2026-11-29
- Added a dropdown listing connected Kinect devices by generation and serial, plus Refresh. One camera is used at a time.
- Automatic startup in **Depth**: use the only connected camera or restore the saved serial when several are connected. If the saved device is absent, select another explicitly.
- Restored Kinect 1 tilt buttons to ±2° following practical feedback.

### 1.1.0 — 2026-11-29
- Added **Kinect 1 / Xbox 360** alongside Kinect 2, including native 640×480 depth/RGB and resolution-aware area masks.
- Added Kinect 1 tilt controls: absolute angle, Level, Up/Down and requested/measured angle feedback.
- Build 2 briefly changed relative tilt to ±1°; 1.2 restores ±2°.

### 1.0.0 — 2026-11-24
- First numbered **Space Input Mapping** release, built with C++ / openFrameworks.
- Kinect 2 GPU/OpenCL depth processing; Depth, RGB, Mix and Split views, depth opacity and purple missing-depth zebra.
- Graphical Rectangle, Circle, Axis rectangle and XY rectangle areas; configurable depth range and percentage coverage, yellow/green matching-pixel feedback and contrasting position markers.
- Editable area names, normalized geometry, automatic JSON saving and filtered Axis/XY position output.
- MQTT settings panel: server, port, optional credentials and root; verified TLS on 8883. Binary, active and position topics, with a maximum 20 Hz publication rate.
- English Help and guide; portable Apple Silicon package with bundled libraries, local ad-hoc signature and settings outside the application bundle.

### Before 1.0 — development builds
- Kinect diagnostics, RGB/depth acquisition, depth-range visualization and Mix alignment work.
- GPU acceleration for Kinect 2, graphical area editing, MQTT integration and position smoothing developed incrementally before the first numbered release.
