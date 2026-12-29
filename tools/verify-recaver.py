#!/usr/bin/env python3
"""Static check against official locally supplied ReLaunch host libs."""
import pathlib,sys,subprocess,re,hashlib
root=pathlib.Path(__file__).resolve().parents[1]
refs=pathlib.Path(sys.argv[1])
src=(root/'src/RecaverPatch.cpp').read_text()
need=set(re.findall(r'"(_Z[NAK][^"]+|_ZdaPv)"',src))
assert len(need)==25
ids={'arm64-v8a':'ac5191cf29f3aa1341cf7b84e3b6db801038dd71','armeabi-v7a':'63de165eb5d80314426868373afbe255bdc0ebcc'}
def cmd(*args):return subprocess.check_output(args,text=True)
for abi,bid in ids.items():
 host=refs/abi/'libswordigo.so';plug=root/'dist/libraries'/abi/'libre-media.so'
 assert bid in cmd('readelf','-n',str(host))
 exports={x.split()[-1] for x in cmd('nm','-D','--defined-only',str(host)).splitlines() if x.split()}
 assert not need-exports,need-exports
 syms=cmd('readelf','--dyn-syms','--wide',str(plug))
 assert all(re.search(r'\b'+x+r'$',syms,re.M) for x in ['mod_init','recaver_mod_init','recaver_mod_shutdown','JNI_OnLoad','JNI_OnUnload'])
 assert not re.search(r'UND\s+_ZN5Caver',syms)
 dyn=cmd('readelf','-d',str(plug));assert 'libmediandk.so' in dyn and 'libc++_shared.so' not in dyn and 'libre-media.so' in dyn
 assert all(x.strip().endswith('0x4000') for x in cmd('readelf','-lW',str(plug)).splitlines() if x.strip().startswith('LOAD'))
 print(abi,'exact 1.4 released host build ID; 25/25 symbols; native exports and 16 KiB ELF alignment OK')
 print('SHA256',hashlib.sha256(plug.read_bytes()).hexdigest())
