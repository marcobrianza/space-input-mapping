#!/usr/bin/env python3
"""Bundle all non-system dylibs; no Developer ID or notarization required."""
from pathlib import Path
import subprocess,shutil,json,hashlib,datetime,plistlib
root=Path(__file__).resolve().parents[1]
source_app=root/'gpu/bin/space_input_mapping.app'
metadata=plistlib.loads((source_app/'Contents/Info.plist').read_bytes())
version=metadata['CFBundleShortVersionString']
assert f'"{version}"' in (root/'gpu/src/AppVersion.h').read_text(), 'UI / bundle version mismatch' 
build=metadata['CFBundleVersion']
suffix=f'_build{build}' if str(build)!='1' else ''
out=root/'dist'/f'space_input_mapping_v{version}{suffix}_macos_arm64'
app=out/'space_input_mapping.app'
if out.exists(): raise SystemExit(f'Refusing to overwrite {out}')
out.mkdir(parents=True)
shutil.copytree(source_app,app,symlinks=True)
fw=app/'Contents/Frameworks';fw.mkdir(exist_ok=True)
exe=app/'Contents/MacOS/space_input_mapping'
def run(*args):return subprocess.check_output([str(a) for a in args],text=True,stderr=subprocess.STDOUT)
def deps(path):return [line.strip().split(' (compatibility')[0] for line in run('otool','-L',path).splitlines()[1:]]
def system(dep):return dep.startswith(('/System/Library/','/usr/lib/'))
queue=[exe];seen=set();report=[]
while queue:
 binary=queue.pop(0)
 if binary in seen:continue
 seen.add(binary)
 for dep in deps(binary):
  if system(dep):continue
  if dep.startswith('@rpath/'):
   source=root/'native-gpu/lib'/Path(dep).name
   if not source.exists():source=fw/Path(dep).name
  elif dep.startswith('@loader_path/'):
   source=binary.parent/dep.removeprefix('@loader_path/')
  else:source=Path(dep)
  if not source.is_file():raise RuntimeError(f'Cannot resolve {dep} for {binary}')
  dest=fw/Path(dep).name
  if not dest.exists():shutil.copy2(source.resolve(),dest);queue.append(dest)
  run('install_name_tool','-change',dep,'@rpath/'+dest.name,binary)
 if binary!=exe:run('install_name_tool','-id','@rpath/'+binary.name,binary)
 # Strip development-machine rpaths, including transitive library search paths.
 lines=run('otool','-l',binary).splitlines()
 for i,line in enumerate(lines):
  if line.strip()=='cmd LC_RPATH':run('install_name_tool','-delete_rpath',lines[i+2].strip().split('path ',1)[1].split(' (offset')[0],binary)
 if binary==exe:run('install_name_tool','-add_rpath','@executable_path/../Frameworks',binary)
 else:run('install_name_tool','-add_rpath','@loader_path',binary)
for binary in seen:
 for dep in deps(binary):
  if not system(dep) and not (dep.startswith('@rpath/') and (fw/Path(dep).name).exists()):raise RuntimeError(f'External dependency: {dep}')
 report.append({'file':str(binary.relative_to(app)),'architecture':run('lipo','-archs',binary).strip(),'dependencies':deps(binary)})
defaults=app/'Contents/Resources/defaults';defaults.mkdir(exist_ok=True)
area_source=root/'gpu/bin/data/areas.json'
mqtt_source=root/'gpu/bin/data/mqtt.json'
shutil.copy2(area_source,defaults/'areas.json')
settings=json.loads(mqtt_source.read_text());settings['username']='';settings['password']=''
(defaults/'mqtt.json').write_text(json.dumps(settings,indent=2)+'\n')
certs=app/'Contents/Resources/certificates';certs.mkdir(exist_ok=True);shutil.copy2('/etc/ssl/cert.pem',certs/'cacert.pem')
(app/'Contents/Resources/dependency-report.json').write_text(json.dumps(report,indent=2)+'\n')
shutil.copy2(root/'docs/user-guide.md',app/'Contents/Resources/read_me.md')
shutil.copy2(root/'docs/user-guide.md',out/'read_me.md')
licenses=app/'Contents/Resources/ThirdPartyLicenses';licenses.mkdir(exist_ok=True)
for base,label in [(root/'framework/of_v0.12.1_osx_release','openFrameworks'),(root/'vendor/libfreenect2','libfreenect2'),*[ (Path('/opt/homebrew/opt')/n,n) for n in ('libusb','jpeg-turbo','mosquitto','openssl@3')]]:
 for path in base.rglob('*'):
  if path.is_file() and any(k in path.name.lower() for k in ('license','copying','copyright','notice')):
   if any(k in path.parts for k in ('build','bin','.git')):continue
   dest=licenses/label/path.relative_to(base);dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,dest)
 # Keep attribution and source reference for Kinect driver.
 if label=='libfreenect2':
  for name in ('README.md','CONTRIB.md'):
   if (base/name).exists():shutil.copy2(base/name,licenses/f'libfreenect2-{name}')
plist=app/'Contents/Info.plist';meta=plistlib.loads(plist.read_bytes());meta['LSMinimumSystemVersion']='15.0';plist.write_bytes(plistlib.dumps(meta))
for dylib in fw.glob('*.dylib'):run('codesign','--force','--sign','-',dylib)
run('codesign','--force','--sign','-',app)
run('codesign','--verify','--deep','--strict',app)

(out/'read_me.txt').write_text(f'''SPACE INPUT MAPPING {version} — Apple Silicon package

1. Extract the ZIP on the other Mac.
2. Copy space_input_mapping.app into Applications (recommended).
3. Connect Kinect power/USB and open the app. A single device starts in Depth.
4. With multiple devices the last serial is restored; otherwise choose in Sensor Settings (K).
   C = RGB view, D = Depth view, M = Mix/Depth.
   If needed: 0 closes USB, 1 scans, 2 opens, 3 starts.

No Xcode, Homebrew or external libraries are required.
This build requires macOS 15 or later and Apple Silicon (arm64), not Intel.
It uses OpenCL/OpenGL supplied by macOS. The previous portable build was reported working on Mac mini M1.
Confirm camera and GPU operation on each new machine.

This package has only an ad-hoc local signature, with no Developer ID
and no Apple notarization. macOS may block downloaded applications.
Try opening the app normally; if blocked, use System Settings >
Privacy & Security > Open Anyway for this application, if available.
Do not disable Gatekeeper or other system protections.

Settings and logs are saved in:
~/Library/Application Support/Space Input Mapping/
areas.json = areas, names and thresholds
mqtt.json = broker and topic prefix
kinect-gpu.log = driver diagnostics

The included areas and MQTT settings are copied only on first launch;
existing user settings are preserved. Default broker:
localhost:1883, no authentication, prefix space/input/. Configure your broker in MQTT Settings (P).

For errors, send the exact macOS version, chip model, error text and
the driver log above. RGB and depth FPS are shown in the app.

Bundled third-party license texts are inside the app at
Contents/Resources/ThirdPartyLicenses.
''')
archive=out.parent/(out.name+'.zip')
run('ditto','-c','-k','--sequesterRsrc','--keepParent',out,archive)
sha=hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix('.zip.sha256').write_text(f'{sha}  {archive.name}\n')
print(json.dumps({'app':str(app),'zip':str(archive),'size_bytes':archive.stat().st_size,'libraries':len(list(fw.glob('*.dylib'))),'sha256':sha},indent=2))
