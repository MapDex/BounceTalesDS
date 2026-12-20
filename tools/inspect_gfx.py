import struct, json

JAR='analysis/jar'
d=open(f'{JAR}/a','rb').read(); pos=0
def u16():
 global pos
 v=struct.unpack_from('>H',d,pos)[0]; pos+=2; return v
def i32():
 global pos
 v=struct.unpack_from('>i',d,pos)[0]; pos+=4; return v
def utf():
 global pos
 n=u16(); s=d[pos:pos+n].decode('utf-8','replace'); pos+=n; return s
n=u16(); infos=[]
for i in range(n): infos.append((utf(),i32(),i32()))
nb=u16(); batches=[]
for i in range(nb):
 t=d[pos]; pos+=1; sc=d[pos]; pos+=1; m=u16(); s=[u16() for _ in range(sc)]; batches.append((t,m,s))
gfx=open(f'{JAR}/b','rb').read()
# Inspect lib 10 (UIMainMenu) which contains map 331/332? map ids 326..?
for bi,(t,m,subs) in enumerate(batches):
 if t!=2: continue
 name,off,ln=infos[m]
 p=off
 imgcount=gfx[p]; p+=1
 base=struct.unpack_from('>h',gfx,p)[0]; p+=2
 scount=struct.unpack_from('>h',gfx,p)[0]; p+=2
 sbytes=struct.unpack_from('>h',gfx,p)[0]; p+=2
 mcount=struct.unpack_from('>h',gfx,p)[0]; p+=2
 if bi in (10,13,27,1,21):
  print('LIB',bi,'off',off,'len',ln,'imgcount',imgcount,'base',base,'scount',scount,'sbytes',sbytes,'mcount',mcount)
  entries=[]
  for i in range(scount):
   sid=struct.unpack_from('>h',gfx,p)[0]; rel=struct.unpack_from('>h',gfx,p+2)[0]; p+=4
   entries.append((sid,rel))
  print(' first5 sprite entries',entries[:5])
  basep=off+9+4*scount
  for sid,rel in entries[:5]:
   q=basep+rel
   flags=gfx[q]; ty=flags&3; is16=(flags&4)!=0
   print('  sid',sid,'rel',rel,'flags',flags,'ty',ty,'16',is16,'bytes',gfx[q:q+32].hex())
  # maps
  mp=off+9+4*scount+sbytes
  for i in range(min(mcount,5)):
   mid=struct.unpack_from('>H',gfx,mp)[0]; vals=struct.unpack_from('>bbbbbbb',gfx,mp+2); mp+=9
   print('  map',mid,vals)
