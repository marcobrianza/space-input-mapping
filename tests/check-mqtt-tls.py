from pathlib import Path
import tempfile,subprocess,socket,time
work=Path(tempfile.mkdtemp(prefix='space-mqtt-tls-',dir='/private/tmp'))
def run(*args):
 result=subprocess.run([str(a) for a in args],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
 if result.returncode:raise RuntimeError(result.stdout+' '+result.stderr)
 return result
openssl='/opt/homebrew/opt/openssl@3/bin/openssl'
run(openssl,'req','-x509','-newkey','rsa:2048','-nodes','-keyout',work/'ca.key','-out',work/'ca.pem','-days','1','-subj','/CN=Space Test CA')
run(openssl,'req','-newkey','rsa:2048','-nodes','-keyout',work/'server.key','-out',work/'server.csr','-subj','/CN=localhost')
(work/'ext').write_text('subjectAltName=DNS:localhost,IP:127.0.0.1\nextendedKeyUsage=serverAuth\n')
run(openssl,'x509','-req','-in',work/'server.csr','-CA',work/'ca.pem','-CAkey',work/'ca.key','-CAcreateserial','-out',work/'server.pem','-days','1','-extfile',work/'ext')
run('/opt/homebrew/bin/mosquitto_passwd','-b','-c',work/'passwords','test-user','test-pass')
(work/'broker.conf').write_text(f'per_listener_settings true\nlistener 18883 127.0.0.1\nallow_anonymous false\npassword_file {work}/passwords\nlistener 8883 127.0.0.1\nallow_anonymous false\npassword_file {work}/passwords\ncertfile {work}/server.pem\nkeyfile {work}/server.key\n')
log=open(work/'broker.log','w');broker=subprocess.Popen(['/opt/homebrew/sbin/mosquitto','-c',str(work/'broker.conf')],stdout=log,stderr=log)
try:
 for _ in range(40):
  if broker.poll() is not None:raise RuntimeError((work/'broker.log').read_text())
  try:
   with socket.create_connection(('127.0.0.1',8883),.1):break
  except OSError:time.sleep(.1)
 cases=[('plain authenticated',18883,'test-pass',work/'ca.pem','yes'),('plain rejected password',18883,'wrong',work/'ca.pem','no'),('TLS authenticated',8883,'test-pass',work/'ca.pem','yes'),('TLS rejected password',8883,'wrong',work/'ca.pem','no'),('TLS untrusted CA rejected',8883,'test-pass','/etc/ssl/cert.pem','no')]
 for label,port,password,ca,expected in cases:
  result=run('tests/mqtt-auth-tls',port,password,ca,expected);print(label+': PASS')
finally:broker.terminate();broker.wait(timeout=5);log.close()
