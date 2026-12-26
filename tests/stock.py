"""Check the standard files against the unmodified HK beta 27 SDK."""
import os, re, sys
from pathlib import Path
kennel=Path(os.environ['KENNEL'])
sdk=kennel/'synth_sdk'
sys.path.insert(0,str(kennel/'tools/kennel'))
import reloc
api=int(re.search(r'^#define\s+OP1_PLUGIN_API\s+(\d+)',(sdk/'op1_plugin.h').read_text(),re.M)[1])
exports=set(re.findall(r'\{\s*"(_\w+)"',(sdk/'kennel/kn_exports.c').read_text()))
for name in ('gestures','browser','fxpresets','library','clipeditor','trigguard'):
    data=Path('dist',name+'.knl').read_bytes()
    obj=reloc.parse(data,api)
    if name=='trigguard':
        rows=reloc.settings_decode(obj['ext'][reloc.EXT_SETTINGS])['rows']
        assert {r['id']:r['default'] for r in rows}==dict(on=1,ms=50,buttons=30,release=1,windows=0,scope=2)
    if name=='browser':
        table=reloc.settings_decode(obj['ext'][reloc.EXT_SETTINGS])
        row,lib=table['rows']
        assert table['title']=='BROWSER' and row['id']=='preview'
        assert lib['id']=='library' and lib['label']=='LIBRARY AUDITION' and lib['default']==1
        assert lib['choices']==[('NO',0),('YES',1)]
        assert row['label']=='SYNTH AUDITION' and row['default']==1
        assert row['choices']==[('NO',0),('YES',1)]
    imports=set(obj['imports'])
    # Querying whether another editor is open is safe. Opening/closing one is not.
    assert not imports.intersection({'_op1_text_entry','_op1_text_entry_close'}), name
    if name=='library':
        assert {'_op1_disk_register','_kn_img_dev','_kn_fat_mount','_kn_fat_flush'} <= imports
        assert '_kn_nfp_register' not in imports
    if imports-exports: raise ValueError((name,imports-exports))
    addresses={n:0x1e00100+64*i for i,n in enumerate(sorted(imports))}
    for base in (0x1000000,0x1400000):
        reloc.relocate(obj,base,addresses)
    print(name,api,len(data),len(imports),'imports checked')
