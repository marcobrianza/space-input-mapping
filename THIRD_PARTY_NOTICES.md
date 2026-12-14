# Third-party notices

Application-owned files are MIT licensed (LICENSE). Included third-party code and bundled libraries retain their upstream terms; this license does not replace them.

- openFrameworks 0.12.1: https://github.com/openframeworks/openFrameworks/tree/0.12.1 (MIT core; bundled dependencies have separate terms).
- ofxKinect: bundled under third_party/ofxKinect, MIT; serial enumeration and attribute-list cleanup modified for this application.
- libfreenect: included C sources in the addon; dual Apache-2.0/GPL-2.0, used under Apache-2.0. License texts and contributor notices are preserved alongside source.
- libfreenect2: https://github.com/OpenKinect/libfreenect2/tree/fd64c5d9b214df6f6a55b4419357e51083f15d93 ; dual Apache-2.0/GPL-2.0, used under Apache-2.0. Fetched separately by the preparation script.
- libusb 1.0.29: https://github.com/libusb/libusb/tree/v1.0.29 ; LGPL-2.1-or-later, dynamically linked. Source: https://github.com/libusb/libusb/releases/tag/v1.0.29 . The application bundle keeps this library separate in Contents/Frameworks; it can be replaced with a compatible build and the bundle re-signed locally.
- libmosquitto, libjpeg-turbo and OpenSSL: dynamically linked; see the exact bundled license texts and dependency-report.json inside the release application's Contents/Resources. Upstream: https://github.com/eclipse-mosquitto/mosquitto , https://github.com/libjpeg-turbo/libjpeg-turbo , https://github.com/openssl/openssl .

The Mac release includes third-party license texts in Contents/Resources/ThirdPartyLicenses. No Kinect firmware, Kinect SDK or Microsoft proprietary driver is included. macOS system frameworks are not redistributed.
