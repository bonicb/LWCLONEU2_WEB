#!/usr/bin/env python3
"""Exercise guided installers against a fake programmer. Never accesses USB."""
import json, os, shutil, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
WINDOWS=os.name=='nt'
FAKE='''import json, os, sys
from pathlib import Path
args=sys.argv[1:]
with open(os.environ['FAKE_LOG'],'a') as f: f.write(json.dumps(args)+'\\n')
ops=[args[i+1] for i,a in enumerate(args) if a=='-U']
mode=os.environ.get('FAKE_MODE','ok')
if any(':w:' in op for op in ops):
    sys.exit(3 if mode=='writefail' else 0)
if mode=='readfail': sys.exit(2)
for op in ops:
    _,rw,path,fmt=op.split(':')
    assert rw=='r'
    if mode=='missing' and path.endswith('lock.txt'): continue
    Path(path).write_text(':00000001FF\\n' if fmt=='i' else '0xff\\n')
'''
class Installer(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='lwc installer ')
        self.root=Path(self.tmp.name); (self.root/'build').mkdir(); (self.root/'bin').mkdir()
        tool='windows/flash-firmware.ps1' if WINDOWS else 'linux/flash-usbasp.sh'
        self.script=self.root/'tools'/tool; self.script.parent.mkdir(parents=True); shutil.copy(ROOT/'tools'/tool,self.script)
        for chip in ['m2560','m16u2']: (self.root/'build'/f'arduino_mega2560__{chip}.hex').write_text(':00000001FF\n')
        fake=self.root/'bin/fake.py';fake.write_text(FAKE)
        if WINDOWS:
            self.exe=self.root/'bin/avrdude.cmd';self.exe.write_text(f'@"{sys.executable}" "{fake}" %*\n')
        else:
            self.exe=self.root/'bin/avrdude';self.exe.write_text(f'#!/bin/sh\nexec "{sys.executable}" "{fake}" "$@"\n');self.exe.chmod(0o755)
        self.log=self.root/'calls.jsonl'
    def tearDown(self): self.tmp.cleanup()
    def run_flash(self,chip='m2560',answers='m2560\nFLASH\n',mode='ok',isp=False):
        env=dict(os.environ,FAKE_LOG=str(self.log),FAKE_MODE=mode);env['PATH']=str(self.exe.parent)+os.pathsep+env['PATH']
        if WINDOWS:
            cmd=['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(self.script),chip,'-Avrdude',str(self.exe)]
            if isp: cmd+=['-Programmer','arduinoisp','-Port','COM5']
        else:
            cmd=['sh',str(self.script),chip]+(['arduinoisp','/dev/ttyACM0'] if isp else [])
        result=subprocess.run(cmd,input=answers,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,cwd=self.root,env=env,timeout=25)
        calls=[json.loads(line) for line in self.log.read_text().splitlines()] if self.log.exists() else []
        return result,calls
    def assert_success(self,chip,isp):
        r,c=self.run_flash(chip,chip+'\nFLASH\n',isp=isp);self.assertEqual(r.returncode,0,r.stdout);self.assertEqual(len(c),2,c)
        self.assertIn(chip,c[0]);self.assertIn(chip,c[1]);self.assertEqual(c[0].count('-U'),6);self.assertEqual(c[1].count('-U'),1)
        self.assertIn(f'flash:w:build/arduino_mega2560__{chip}.hex:i',c[1]);self.assertIn('stk500v1' if isp else 'usbasp',c[0]);self.assertNotIn('-F',c[1]);self.assertNotIn('-V',c[1]);self.assertTrue(list((self.root/'board-backups').glob('*/lock.txt')))
    def test_usbasp(self): self.assert_success('m2560',False)
    def test_arduinoisp(self): self.assert_success('m16u2',True)
    def test_read_failure(self):
        r,c=self.run_flash(mode='readfail');self.assertNotEqual(r.returncode,0);self.assertEqual(len(c),1)
    def test_missing_backup(self):
        r,c=self.run_flash(mode='missing');self.assertNotEqual(r.returncode,0);self.assertEqual(len(c),1)
    def test_cancel(self):
        r,c=self.run_flash(answers='m2560\nNO\n');self.assertNotEqual(r.returncode,0);self.assertEqual(len(c),1)
    def test_wrong_header_confirmation(self):
        r,c=self.run_flash(answers='m16u2\nFLASH\n');self.assertNotEqual(r.returncode,0);self.assertEqual(c,[])
    def test_missing_hex(self):
        (self.root/'build/arduino_mega2560__m2560.hex').unlink();r,c=self.run_flash();self.assertNotEqual(r.returncode,0);self.assertEqual(c,[])
    def test_write_failure(self):
        r,c=self.run_flash(mode='writefail');self.assertNotEqual(r.returncode,0);self.assertEqual(len(c),2)
if __name__=='__main__': unittest.main(verbosity=2)
