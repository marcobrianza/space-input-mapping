#!/usr/bin/env python3
"""Prepare the pinned driver and exact Kinect 1 addon in a local OF release."""
from pathlib import Path
import shutil,subprocess
root=Path(__file__).resolve().parents[1]
of=root/'framework/of_v0.12.1_osx_release'
if not (of/'libs/openFrameworksCompiled/project/osx/CoreOF.xcconfig').is_file():
 raise SystemExit('Extract the openFrameworks 0.12.1 macOS release into framework/of_v0.12.1_osx_release first; see docs/build-macos.md')
driver=root/'vendor/libfreenect2';driver.parent.mkdir(exist_ok=True)
revision='fd64c5d9b214df6f6a55b4419357e51083f15d93'
if not driver.exists():subprocess.run(['git','clone','https://github.com/OpenKinect/libfreenect2.git',str(driver)],check=True)
if subprocess.check_output(['git','-C',str(driver),'status','--porcelain'],text=True).strip():raise SystemExit('Driver checkout has local changes; preserve them before preparing dependencies')
subprocess.run(['git','-C',str(driver),'checkout',revision],check=True)
# Preserve the stock addon before installing our version; never silently lose it.
target=of/'addons/ofxKinect';backup=of/'addons/ofxKinect.upstream-backup'
if target.exists() and not backup.exists():shutil.copytree(target,backup)
shutil.copytree(root/'third_party/ofxKinect',target,dirs_exist_ok=True)
print('Prepared pinned libfreenect2 and modified ofxKinect')
