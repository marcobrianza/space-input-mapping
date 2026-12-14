"""Integration test against an isolated local broker; no external MQTT server used."""
import subprocess,time,socket,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
work=Path(tempfile.mkdtemp(prefix='blob-mqtt-',dir='/private/tmp'))
(work/'broker.conf').write_text('listener 18884 127.0.0.1\nallow_anonymous true\n')
subprocess.run(['clang++','-std=c++17','-I/opt/homebrew/include',str(root/'tests/mqtt-blobs.cpp'),'-L/opt/homebrew/lib','-lmosquitto','-o',str(work/'mqtt-blobs')],check=True)
broker=subprocess.Popen(['/opt/homebrew/sbin/mosquitto','-c',str(work/'broker.conf')],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
subscriber=None
try:
 for _ in range(30):
  if broker.poll() is not None:raise RuntimeError('Local test broker failed to start')
  try:
   with socket.create_connection(('127.0.0.1',18884),.1):break
  except OSError:time.sleep(.1)
 else:raise RuntimeError('Local test broker timed out')
 subscriber=subprocess.Popen(['/opt/homebrew/bin/mosquitto_sub','-h','127.0.0.1','-p','18884','-t','check/#','-v'],stdout=subprocess.PIPE,text=True)
 time.sleep(.2)
 subprocess.run([str(work/'mqtt-blobs')],check=True)
 time.sleep(.2);subscriber.terminate()
 messages=subscriber.communicate(timeout=3)[0].splitlines()
 assert messages==['check/stage/101 0.250 0.750','check/stage/102 0.800 0.200','check/stage/102 0.900 0.300'],messages
 print('PASS: short per-blob topics, XY payloads, no legacy blob topics, unchanged suppression and silent disappearance')
finally:
 if subscriber and subscriber.poll() is None:subscriber.terminate();subscriber.wait()
 broker.terminate();broker.wait()
