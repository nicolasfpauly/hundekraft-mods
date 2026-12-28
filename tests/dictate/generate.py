import math,ctypes as c,espeakng_loader as e, pathlib
P=pathlib.Path('dictate')
with (P/'tables.h').open('w') as f:
 for name,values in [('win',[.5-.5*math.cos(i*math.tau/127) for i in range(128)]),('cs',[math.cos(i*math.tau/128) for i in range(64)]),('sn',[math.sin(i*math.tau/128) for i in range(64)])]:
  print('static const int16_t '+name+'[]={'+','.join(str(round(v*16384)) for v in values)+'};',file=f)
lib=e.load_library()
c.CDLL(None).srand(42)
print(e.get_data_path(),lib)
from array import array
import subprocess
subprocess.check_call(['cc','-shared','-fPIC','-O2','model.c','-o','model.so'])
m=c.CDLL('./model.so')
m.word.restype=c.c_char_p
assert lib.espeak_Initialize(2,0,str(pathlib.Path(e.get_data_path()).parent).encode(),0)==22050
buf=array('h')
@c.CFUNCTYPE(c.c_int,c.POINTER(c.c_short),c.c_int,c.c_void_p)
def callback(x,n,events):
 if n:buf.extend(x[:n])
 return 0
lib.espeak_SetSynthCallback(callback)
def voice(i,v,speed):
 del buf[:]
 assert not lib.espeak_SetVoiceByName(v.encode()),v
 lib.espeak_SetParameter(1,speed,0)
 w=m.word(i)
 if w==b"synthe": w="synthé".encode("utf8")
 assert not lib.espeak_Synth(w,len(w)+1,0,1,0,1,None,None)
 x=array('h',[(a+b)//2 for a,b in zip(buf[::2],buf[1::2])])
 if speed==185: (pathlib.Path("samples")/("%02d.raw"%(i+20*["fr","fr-BE","fr+f2","fr+m3"].index(v)))).write_bytes(x.tobytes())
 o=(c.c_int8*336)()
 assert m.make((c.c_short*len(x))(*x),len(x),o),w
 return o
pathlib.Path("samples").mkdir(exist_ok=True)
bank=[[voice(i,v,s) for v,s in [('fr',155),('fr-BE',175),('fr+f3',160)]] for i in range(20)]
with (P/'factory.h').open('w') as f:
 print('static const Print factory[WORDS][3]={',file=f)
 for models in bank:
  print('{',file=f)
  for o in models:print('{{'+','.join('{'+','.join(map(str,o[j:j+12]))+'}' for j in range(0,336,12))+'}},',file=f)
  print('},',file=f)
 print('};',file=f)
for v in ['fr','fr-BE','fr+f2','fr+m3']:
 scores=[]
 for i in range(20):
  o=voice(i,v,185)
  a,b=sorted((min(m.score(o,k) for k in models),j) for j,models in enumerate(bank))[:2]
  scores.append((a[0],b[0]-a[0],a[1]==i))
 print(v,sum(t[2] for t in scores),max(t[0] for t in scores),min(t[1] for t in scores),scores[:4])
