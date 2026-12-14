# Build on macOS / Apple Silicon

The included Xcode project is the project used for 1.3.0. It expects this layout:

```text
gpu/                       app sources and Xcode project
framework/of_v0.12.1_osx_release/
third_party/ofxKinect/      modified addon; source, not a prebuilt archive
vendor/libfreenect2/        fetched at the pinned revision below
native-gpu/                locally built libfreenect2 headers/library
```

## Prerequisites

- Apple Silicon Mac, macOS 15 or later for the distributed dependencies.
- Full Xcode, opened once to complete setup, and its command-line tools.
- Homebrew packages: `cmake`, `pkg-config`, `libusb`, `jpeg-turbo`, `mosquitto`, `openssl@3`.
- The **macOS 0.12.1 release package** of [openFrameworks](https://openframeworks.cc/download/), extracted as `framework/of_v0.12.1_osx_release`. Use the release package with its bundled dependencies, not just the GitHub source archive.

The current project uses `/opt/homebrew`; adjust `gpu/Project.xcconfig` for a different Homebrew location. Its Xcode project still has the historical filename/target `emptyExample`.

## Prepare and compile

```sh
brew install cmake pkg-config libusb jpeg-turbo mosquitto openssl@3
python3 scripts/prepare-dependencies.py
bash scripts/build-macos.sh
```

The preparation script fetches libfreenect2 revision `fd64c5d9b214df6f6a55b4419357e51083f15d93` from OpenKinect and installs the included modified ofxKinect into the local openFrameworks release. It does not download the openFrameworks distribution for you. The build script enables OpenCL, disables CUDA/OpenGL driver processing and builds arm64, then builds openFrameworks and the app using Xcode. These setup scripts formalize the working development layout; a full clean-machine dependency bootstrap has not yet been validated.

Output: `gpu/bin/space_input_mapping.app`. Development runs use `gpu/bin/data`; the portable package uses Application Support. To create that portable package:

```sh
python3 scripts/package-macos.py
```

Packaging collects non-system dynamic libraries, rewrites their paths, adds CA certificates/license notices/defaults and applies an ad-hoc signature. It refuses to overwrite an existing version output. Public packaging uses **only repository defaults**, never the developer's Application Support settings.

## Kinect 1 modifications

`third_party/ofxKinect` contains the exact addon/C sources used in the working project. The addon adds enumeration by serial/index and fixes freeing the original libfreenect attribute-list head after enumeration. The Xcode target compiles these C/C++ sources directly; replacing them with an unmodified addon will lose the serial enumeration API.

## Validation

Tracker and camera-choice tests can run without a Kinect. For a build/release, also test physical Kinect capture, both generations where available, GPU depth on Kinect 2, all area types, mixed-view geometry, MQTT and clean first-launch settings on another Mac. Do not infer hardware compatibility from compilation alone.
