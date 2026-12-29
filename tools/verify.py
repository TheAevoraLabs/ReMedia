#!/usr/bin/env python3
# Run with user-provided golden and ReLaunch libs, never downloads game data.
import subprocess, pathlib, re, sys, hashlib
root=pathlib.Path(__file__).resolve().parents[1]
golden=pathlib.Path(sys.argv[1]);recaver=pathlib.Path(sys.argv[2])
source=(root/'src/Plugin.cpp').read_text()
symbols=sorted(set(re.findall(r'"(_ZN5Caver\d[^"]+|_ZdaPv)"',source))-{'_ZN5Caver12VideoManager8InstanceEv'})
assert len(symbols)==13
ids={'arm64-v8a':'e873fdc863ac0e1f90db78fcc385f1168893a443','armeabi-v7a':'8825137eb66a6bd9a6a6c3c088b17ca8876fbc95'}
def cmd(*args):return subprocess.check_output(args,text=True)
for abi,identity in ids.items():
 host=golden/abi/'libswordigo.so';rec=recaver/abi/'libswordigo.so';plug=root/'dist/libraries'/abi/'libre-media.so'
 assert identity in cmd('readelf','-n',str(host))
 raw=cmd('readelf','-Ws',str(host));names={x.split()[7] for x in raw.splitlines() if len(x.split())>=8 and x.split()[6]!='UND'}
 missing=set(symbols)-names;assert not missing,missing
 r=cmd('readelf','-Ws',str(rec));assert 'recaver_query_service_v1' in r and '_ZN5Caver12VideoManager8InstanceEv' in r
 syms=cmd('readelf','--dyn-syms','--wide',str(plug));assert all(re.search(r'\b'+x+r'$',syms,re.M) for x in ['mod_init','recaver_mod_init','recaver_mod_shutdown','JNI_OnLoad','JNI_OnUnload'])
 assert not re.search(r'UND\s+_ZN5Caver',syms)
 dyn=cmd('readelf','-d',str(plug));assert 'libmediandk.so' in dyn and 'libc++_shared.so' not in dyn and 'libre-media.so' in dyn
 assert all(x.strip().endswith('0x4000') for x in cmd('readelf','-lW',str(plug)).splitlines() if x.strip().startswith('LOAD'))
 print(abi,'stock identity OK, 13/13 native symbols, ReCaver markers found, exports, dependencies and ELF 16KiB load alignment OK')
 print('sha256',hashlib.sha256(plug.read_bytes()).hexdigest())
