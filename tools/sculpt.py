"""Build the island's original characters, animation tracks and scenery as GLB files."""
import math, struct, json, random
from pathlib import Path
import numpy as np
from math import sin,cos,pi,radians
from embreex import rtcore_scene
from embreex.mesh_construction import TriangleMesh
assets=Path(__file__).resolve().parents[1]/"app/src/main/assets"
def rgb(s):return np.array(list(bytes.fromhex(s)),float)/255
def unit(v):return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-10)
def rotation(x=0,y=0,z=0):
    a,b,c=map(radians,(x,y,z))
    return np.array([[1,0,0],[0,cos(a),-sin(a)],[0,sin(a),cos(a)]])@np.array([[cos(b),0,sin(b)],[0,1,0],[-sin(b),0,cos(b)]])@np.array([[cos(c),-sin(c),0],[sin(c),cos(c),0],[0,0,1]])
def begin():
    global parts,tracks,current
    parts={};tracks={}
    part("Root")
def part(name,p=(0,0,0),parent="Root"):
    global current
    current=name
    parts[name]=(np.array(p,dtype=float),parent,[],[])
def mesh(v,f,col):
    p,_,vs,fs=parts[current]
    n=sum(len(a) for a in vs)
    vs.append(np.column_stack((v-p,np.broadcast_to(rgb(col) if isinstance(col,str) else col,(len(v),3)))))
    fs.append(f+n)
def grid(m,n):
    i,j=np.mgrid[:m,:n]
    a=i*n+j;b=i*n+(j+1)%n
    return np.stack([a,a+n,b,b,a+n,b+n],axis=-1).reshape(-1,3)
def ball(pos,size,col,z=0,x=0,y=0,powr=1,taper=0,res=20):
    m=res*2//3;n=res
    a,b=np.meshgrid(np.linspace(-pi/2,pi/2,m+1),np.arange(n)*2*pi/n,indexing="ij")
    h=np.sin(a);w=np.cos(a)*(1-taper*h)
    v=np.stack((w*np.cos(b),h,w*np.sin(b)),axis=-1).reshape(-1,3)
    v=np.sign(v)*np.abs(v)**powr*size
    mesh(v@rotation(x,y,z).T+pos,grid(m,n),col)
def curve(points,r,col,n=9):
    path=np.array(points,float)
    t=unit(np.gradient(path,axis=0))
    v=unit(np.cross(t,np.eye(3)[np.argmin(abs(t).max(axis=0))]))
    u=np.cross(t,v)
    a=np.arange(n)[:,None]*2*pi/n
    rr=np.broadcast_to(r,(len(path),))[:,None,None]
    vs=path[:,None,:]+rr*(np.cos(a)*u[:,None,:]+np.sin(a)*v[:,None,:])
    mesh(vs.reshape(-1,3),grid(len(path)-1,n)[:,::-1],col)
def arc(p,q,r,w,c):
    curve([(1-t)**2*np.array(p)+2*t*(1-t)*np.array(q)+t*t*np.array(r) for t in np.linspace(0,1,12)],w,c)
    for pt in p,r:ball(pt,w,c,res=8)
def flower(pos,s=1,col="FFFCDA",center="FFAD31",angle=0):
    for i in range(5):
        a=(72*i+angle)
        ball(np.array(pos)+s*np.array([-.094*sin(radians(a)),.094*cos(radians(a)),0]),np.array([.066,.102,.044])*s,col,a,res=10)
    ball(np.array(pos)+[0,0,.046*s],.073*s,center,res=12)
def bake(v,n,f):
    scene=rtcore_scene.EmbreeScene()
    geom=TriangleMesh(scene,v.astype('f'),f.astype('i'))
    start=(v+n*.006).astype('f')
    ao=np.zeros(len(v))
    for i in range(64):
        y=(i+.5)/32-1;a=i*2.39996
        d=np.array([cos(a)*(1-y*y)**.5,y,sin(a)*(1-y*y)**.5])
        angle=(n*d).sum(axis=1)
        ray=np.broadcast_to(d,n.shape).copy()
        ray[angle<0]*=-1
        depth=scene.run(start,ray.astype('f'),query='DISTANCE')
        ao+=np.exp(-depth/.22)*abs(angle)
    return np.maximum(1-ao[:,None]*.019,.61)
def save(file,ao=True):
    data=bytearray()
    gltf=dict(asset=dict(version="2.0",generator="Meadow sculpt"),scenes=[dict(nodes=[0])],scene=0,
              nodes=[],meshes=[],bufferViews=[],accessors=[],buffers=[])
    def add(k,d):
        gltf[k].append(d);return len(gltf[k])-1
    def acc(ar,typ,dt='f'):
        a=np.array(ar,dtype=dt)
        view=add('bufferViews',dict(buffer=0,byteOffset=len(data),byteLength=a.nbytes))
        data.extend(a.tobytes());data.extend(b'\0'*(-len(data)%4))
        return add('accessors',dict(bufferView=view,componentType={'I':5125,'f':5126}[dt],count=len(a),type=typ,min=a.reshape(len(a),-1).min(0).tolist(),max=a.reshape(len(a),-1).max(0).tolist()))
    names=list(parts);vv=[];ff=[];count=0
    for name,(p,parent,vs,fs) in parts.items():
        node=dict(name=name,translation=(p-parts[parent][0]).tolist())
        if vs:
            v=np.concatenate(vs);f=np.concatenate(fs)
            vv.append(v[:,:3]+p);ff.append(f+count);count+=len(v)
        if name!='Root':gltf['nodes'][names.index(parent)].setdefault('children',[]).append(len(gltf['nodes']))
        add('nodes',node)
    v=np.concatenate(vv);f=np.concatenate(ff);norm=np.zeros_like(v)
    a,b,c=v[f].transpose(1,0,2)
    fn=unit(np.cross(b-a,c-a))
    for idx in f.T:np.add.at(norm,idx,fn)
    norm=unit(norm)
    # Weld the pole normals of each ellipsoid.
    _,ids=np.unique(v.round(5),return_inverse=True,axis=0)
    ids=ids.ravel();sums=np.zeros_like(v);np.add.at(sums,ids,norm);norm=unit(sums[ids])
    shade=bake(v,norm,f) if ao else np.ones((len(v),1))
    start=0
    for i,(p,parent,vs,fs) in enumerate(parts.values()):
        if not vs:continue
        v=np.concatenate(vs);s=slice(start,start+len(v));start+=len(v)
        attrs=dict(POSITION=acc(v[:,:3],"VEC3"),NORMAL=acc(norm[s],"VEC3"),COLOR_0=acc((v[:,3:]*shade[s])**2.2,"VEC3"))
        gltf["nodes"][i]['mesh']=add("meshes",dict(primitives=[dict(attributes=attrs,indices=acc(np.concatenate(fs).flatten(),"SCALAR","I"))]))
    if tracks:gltf['animations']=[]
    for name,clip in tracks.items():
        channels=[];samplers=[]
        for node,prop,keys in clip:
            timed=[];values=[]
            for time,value in keys:
                timed.append(time)
                if prop=="rotation":
                    angle=math.radians(value[1])/2
                    value=[*(np.eye(3)[value[0]]*sin(angle)),cos(angle)]
                if prop=="translation":
                    p,parent,*_=parts[node]
                    value=value+p-parts[parent][0]
                values.append(value)
            channels.append(dict(sampler=len(samplers),target=dict(node=names.index(node),path=prop)))
            samplers.append(dict(input=acc(timed,"SCALAR"),output=acc(values,"VEC4" if prop=="rotation" else "VEC3")))
        add('animations',dict(name=name,channels=channels,samplers=samplers))
    gltf["buffers"]=[dict(byteLength=len(data))]
    j=json.dumps(gltf,separators=(',',':')).encode();j+=b' '*(-len(j)%4)
    (assets/(file+'.glb')).write_bytes(struct.pack('<4s4I',b'glTF',2,len(j)+len(data)+28,len(j),0x4e4f534a)+j+struct.pack('<II',len(data),0x004e4942)+data)
    print(file,len(data),flush=True)
def motion():
    def key(node,prop,values):tracks.setdefault(clip,[]).append((node,prop,values))
    def turn(node,axis,*values):key(node,"rotation",[(t,(axis,v)) for t,v in values])
    def blink(*values):key("Eyes","scale",[(t,[1,v,1]) for t,v in values])
    def bounce(*values):key("Root","translation",[(t,[0,v,0]) for t,v in values])
    def scale(*values):key("Body","scale",[(t,[1-(v-1)*.45,v,1]) for t,v in values])
    clip='Idle'
    scale((0,1),(1,1.034),(2,1),(3,1.03),(4,1))
    turn("Head",1,(0,0),(1,-6),(2,0),(3,7),(4,0))
    blink((0,1),(1.1,1),(1.17,.07),(1.25,1),(3.32,1),(3.38,.08),(3.46,1),(4,1))
    turn("Tail",1,*[(i/4,sin(i*pi/2)*26) for i in range(17)])
    for s in (-1,1):
        turn("Ear"+str(s),2,*[(i/2,s*sin(i*pi/2)*5) for i in range(9)])
        turn("Arm"+str(s),2,(0,0),(1,s*6),(2,0),(3,s*6),(4,0))
    clip='Wave'
    turn("Arm1",2,(0,0),(.32,114),(.54,144),(.76,105),(.98,144),(1.2,105),(1.43,136),(1.8,0))
    turn("Head",2,(0,0),(.36,12),(1.4,9),(1.8,0))
    turn("Body",2,(0,0),(.34,5),(1.45,5),(1.8,0))
    blink((0,1),(.3,1),(.38,.04),(.54,1),(1.8,1))
    clip='Jump'
    scale((0,1),(.16,.84),(.27,1.09),(.5,1),(.85,1),(.96,.81),(1.16,1.04),(1.36,1))
    bounce((0,0),(.2,0),*[(.2+i*.065,.64*4*i*(10-i)/100) for i in range(1,11)],(1.36,0))
    for s in (-1,1):
        turn('Arm'+str(s),2,(0,0),(.17,-s*13),(.41,105*s),(.78,96*s),(1.13,0))
        turn('Ear'+str(s),2,(0,0),(.42,-s*16),(.83,s*24),(1.14,-s*9),(1.36,0))
    blink((0,1),(.12,.04),(.21,1),(.84,1),(.92,.04),(1.1,1))
    clip='Spin'
    turn("Root",1,(0,0),(.22,-18),(.47,81),(.7,187),(.93,296),(1.18,379),(1.52,360))
    for s in (-1,1):turn('Arm'+str(s),2,(0,0),(.36,s*55),(1.1,s*55),(1.52,0))
    bounce((0,0),(.2,0),(.56,.12),(.85,.14),(1.16,0),(1.52,0))
    clip='Nap'
    blink((0,1),(.42,.05),(3.38,.05),(3.6,1),(3.72,.08),(3.86,1))
    turn('Head',2,(0,0),(.7,-17),(1.5,-12),(2.4,-19),(3.3,-14),(3.9,0))
    scale((0,1),(.6,.88),(1.5,.92),(2.4,.87),(3.28,.92),(3.63,1.07),(3.9,1))
    for s in (-1,1):turn('Ear'+str(s),2,(0,0),(.6,-18*s),(3.3,-15*s),(3.9,0))
    clip='Pet'
    blink((0,1),(.28,.051),(1.37,.055),(1.52,1),(1.78,1))
    scale((0,1),(.23,.94),(.46,.965),(.78,.946),(1.09,.96),(1.41,.932),(1.66,1.017),(1.78,1))
    turn('Head',2,(0,0),(.28,10),(.65,-7),(1.03,9),(1.39,-7),(1.78,0))
    turn("Tail",1,*[(i*.11,sin(i*.988)*32) for i in range(17)])
    for s in (-1,1):
        turn('Ear'+str(s),2,(0,0),(.24,-11*s),(.57,-21*s),(.86,-8*s),(1.35,-15*s),(1.61,5*s),(1.78,0))
        turn('Arm'+str(s),2,(0,0),(.39,s*9),(1.35,s*6),(1.78,0))
    clip='Butterfly'
    turn('Arm1',2,(0,0),(.41,16),(.81,69),(1.32,93),(1.74,91),(2.69,94),(3.17,91),(3.54,107),(4.17,27),(4.7,0))
    turn('Arm-1',2,(0,0),(1.,-11),(2.47,-4),(3.48,-16),(4.7,0))
    turn('Head',1,(0,0),(.38,-14),(1.07,17),(1.53,25),(3.12,24),(3.67,34),(4.32,-16),(4.7,0))
    blink((0,1),(.6,1),(.68,.055),(.77,1),(2.47,1),(2.55,.04),(2.69,1),(4.7,1))
    turn('Tail',1,*[(i/5,sin(1.09*i)*22) for i in range(24)])
    for s in (-1,1):
        turn('Ear'+str(s),2,(0,0),(.43,8*s),(1.1,-12*s),(1.51,9*s),(2.51,4*s),(3.3,16*s),(4.7,0))
def friend(k):
    begin()
    cream="FFF1D2";ink="482A32"
    fur=["FFF2D8","F59848","F5EADB"][k]
    dark=["F4BB75","914736","564249"][k]
    coat=["58BCAC","568BC8","F8B644"][k]
    belt=["268E8A","345786","E18429"][k]
    scarf=["FF8245","FFE379","DD6550"][k]
    for s in [-1,1]:
        ball((s*.32,.24,.09),(.265,.24,.345),fur,y=s*15)
        ball((s*.32,.18,.14),(.25,.165,.335),dark,y=s*12)
    part("Body",(0,.34,0))
    ball((0,.83,0),(.633,.645,.544),coat,taper=.16)
    ball((0,.63,.486),(.289,.175,.084),belt,powr=.76)
    ball((0,.663,.502),(.262,.163,.087),coat,powr=.7)
    flower((0,.67,.596),.49)
    for s in [-1,1]:
        ball((s*.321,1.025,.413),(.098,.313,.052),belt,-s*15,y=s*22)
        ball((s*.28,.887,.508),(.057,.059,.033),"FFCC54",y=s*22)
    ball((0,1.258,0),(.66,.18,.597),scarf,z=-5)
    ball((-.38,1.038,.536),(.117,.24,.072),scarf,-24,taper=.17)
    ball((-.168,1.038,.57),(.102,.2,.056),scarf,17,taper=.2)
    ball((-.281,1.21,.566),(.148,.124,.103),scarf)
    # Small leather daypack
    ball((0,.916,-.52),(.452,.436,.21),"B7653D",powr=.61)
    ball((0,1.099,-.59),(.471,.208,.182),"E49448",powr=.65)
    ball((0,.929,-.77),(.071,.082,.029),"FFDC6D")
    part("Tail",(0,.56,-.39),"Body")
    if k==1:
        ball((.18,.64,-.81),(.28,.28,.58),fur,x=18,y=-19)
        ball((.311,.775,-1.219),(.193,.201,.24),cream,x=18,y=-19)
    else:ball((0,.55,-.64),.223,fur if not k else dark)
    for s in [-1,1]:
        part("Arm"+str(s),(s*.536,1.127,.044),"Body")
        ball((s*.729,.876,.106),(.184,.279,.191),cream if k!=2 else dark,s*30)
        ball((s*.652,1.025,.065),(.235,.268,.239),coat,s*30)
        ball((s*.721,.927,.096),(.233,.078,.244),belt,s*30)
    part("Head",(0,2.1,0),"Body")
    ball((0,2.115,0),(1.154,.888,.973),fur,powr=.93,taper=.092,res=48)
    if k==1:
        for s in [-1,1]:
            ball((s*.496,1.822,.582),(.586,.345,.347),cream,z=s*13,y=s*31,res=32)
            ball((s*.969,1.916,.16),(.274,.161,.259),fur,z=s*28,taper=-.24)
    if k==2:
        for s in [-1,1]:ball((s*.489,2.069,.826),(.304,.337,.099),dark,z=s*27,y=s*21,res=32)
    if k==0:
        for i in range(3):ball((.19*(i-1),2.89+(i%2)*.04,.356),(.129,.199,.126),fur,z=-28)
    for s in (-1,1):
        # Cheek blush and freckles
        ball((s*.714,1.894,.768),(.166,.082,.032),"FF9C88",x=12,y=s*34)
        for j in (-1,1):ball((s*(.71+j*.045),1.898,.799-j*.028),(.013,.031,.015),"FFE1BD",z=-17,y=s*34,res=10)
        if k!=2:ball((s*.442,2.42,.857),(.11,.037,.03),"9B5F43" if k==0 else cream,z=s*9,y=s*24)
    ball((0,1.947,.961),(.265,.174,.066),"FFF6E3")
    ball((0,2.017,1.031),(.074,.051,.036),ink,taper=-.3)
    for s in [-1,1]:arc((0,1.955,1.034),(s*.045,1.857,1.039),(s*.118,1.933,1.028),.017,ink)
    part("Eyes",(0,2.121,.947),"Head")
    for s in [-1,1]:
        ball((s*.456,2.121,.921),(.124,.171,.072),ink,y=s*19,res=28)
        ball((s*.449,2.059,.977),(.083,.077,.025),"8E4D32",y=s*19)
        ball((s*.437-.026,2.185,.99+s*.011),(.043,.049,.016),"FFFDF1",y=s*19,res=16)
        ball((s*.435+.046,2.08,1.001-s*.014),.019,"FFDC8D",res=10)
    for s in [-1,1]:
        part("Ear"+str(s),(s*.83,2.651,.0),"Head")
        if k==0:
            ball((s*1.176,2.422,.031),(.343,.709,.392),dark,z=s*27,taper=.2,res=30)
            ball((s*1.229,2.414,.347),(.205,.497,.111),"FFCC9D",z=s*27,taper=.17)
        elif k==1:
            ball((s*.811,2.831,0),(.385,.576,.263),fur,z=-s*18,taper=.55,res=30)
            ball((s*.86,2.915,.181),(.201,.35,.111),"944733",z=-s*18,taper=.52)
        else:
            ball((s*.891,2.795,0),(.393,.39,.215),dark)
            ball((s*.923,2.825,.146),(.227,.227,.105),"BB7771")
    part("Crown",(0,2.99,0),"Head")
    if k==0:
        arc((0,2.97,0),(-.08,3.185,0),(.05,3.269,0),.036,"589654")
        ball((.202,3.303,0),(.14,.283,.09),"95D754",z=-58,taper=.3)
        ball((-.183,3.207,0),(.108,.237,.084),"67C264",z=66,taper=.28)
        flower((.83,2.69,.568),1.26,angle=10)
        flower((1.062,2.511,.488),.672,"FFF3AC","FF8447",30)
    elif k==1:
        ball((0,2.964,.115),(.641,.199,.526),"4D9983",z=8)
        ball((.037,3.153,.11),(.066,.123,.069),"305C5B",z=-22)
        flower((-.354,2.98,.559),.788)
    else:
        ball((0,2.983,0),(.437,.199,.399),"EE7248")
        for s in [-1,1]:ball((s*.124,3.183,0),(.075,.197,.063),"72B84D",z=-s*64)
        ball((0,3.211,0),(.049,.111,.055),"745040",z=-19)
    motion()
    save(["mugi","maple","tuan"][k])
if __name__=='__main__':
    for k in range(3):friend(k)
