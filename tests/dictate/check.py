import os,re,sys,pathlib
from pathlib import Path
k=Path(os.environ['KENNEL'])
sys.path.insert(0,str(k/'tools/kennel'))
import reloc
sdk=k/'synth_sdk'
api=int(re.search(r'^#define\s+OP1_PLUGIN_API\s+(\d+)', (sdk/'op1_plugin.h').read_text(),re.M)[1])
exports=set(re.findall(r'\{\s*"(_\w+)"',(sdk/'kennel/kn_exports.c').read_text()))
for name in ['dictate','library','clipeditor']:
 raw=Path('dist' if name=='dictate' else 'dist/dictate-fr',name+'.knl').read_bytes()
 p=reloc.parse(raw,api)
 imports=set(p['imports'])
 assert not imports-exports,imports-exports
 assert not imports&{'_kn_bank_busy','_kn_nfp_register'}
 for base in (0x01000000,0x01400000):
  reloc.relocate(p,base,{n:0x01E00100+64*i for i,n in enumerate(sorted(imports))})
 print(name,len(raw),'bytes',len(imports),'imports OK, relocations OK')
