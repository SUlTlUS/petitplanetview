"""Second environment. The crescent and planks use actual geometry, with the sea in the ground pass."""
import sculpt as g
from sculpt import *

def build(slab,ring,leaf,fir):
    random.seed(9804)
    r=random.uniform
    pick=random.choice
    part('BayDock')
    # Circular timber lookout with concentric brass inlay
    def strip(ri,ro,y,col,segments=64):
        a=np.arange(segments)*2*pi/segments
        p=np.stack([np.cos(a),np.zeros_like(a),np.sin(a)],axis=1)
        v=np.concatenate([p*ri,p*ro])+[0,y,0]
        mesh(v,grid(1,segments)[:,::-1],col)
    ring((0,0,0),[(-.325,1.78,1.78),(-.246,1.963,1.963),(-.116,1.962,1.962),(-.059,1.91,1.91),(-.056,0,0)],"784B40",steps=68)
    for j in range(-7,8):
        z=.25*j
        extent=np.sqrt(1.975**2-z*z)
        slab((0,-.057,z),(extent,.055,.123),pick(["D18A56","DF9A60","D0905C","CB8051","DF985D"]),bevel=.034)
        if abs(j)<7:
            for s in [-1,1]:
                x=s*(extent-.362)
                for i in range(2):
                    ball((x,-.009,z+.116*(i-.5)),(.022,.016,.022),"654045",res=6)
        for k in range(4):
            x0=r(-extent*.64,extent*.64)
            ball((x0,-.002,z+r(-.101,.101)),(r(.059,.273),.003,.006),"B57147",res=6)
    strip(1.76,1.832,.003,"EBAF5C");strip(1.704,1.718,.002,"FFCD74")
    for s in (-1,1):
        for j in [-1,0,1]:
            x=s*(1.847-.293*abs(j));z=j*1.013
            ring((x,0,z),[(-.69,.13,.13),(.387,.13,.13),(.411,.154,.154),(.511,.154,.154),(.535,.131,.131),(.536,.001,.001)],"A46749",steps=11)
            for k in range(3):
                ring((x,0,z),[(.21+k*.044,.137,.137),(.23+k*.044,.149,.149),(.254+k*.044,.138,.138)],"F3B968",steps=12)
        for j in [0,1]:
            curve([(s*(1.554+.293*t),.337-.169*sin(pi*t),(1-t)*(-1+2*j)) for t in np.linspace(0,1,14)],.028,"FFD78A",n=7)
        for j in [-1,1]:
            x=s*1.554;z=j*1.013
            ring((x,0,z),[(.54,.108,.108),(.59,.16,.16),(.636,.144,.144)],"683F39",steps=8)
            ring((x,0,z),[(.902,.184,.184),(.933,.18,.18),(1.049,.04,.04),(1.102,.011,.011)],"764744",steps=8)
            for i in [-1,1]:slab((x+i*.119,.771,z+.071),(.011,.15,.011),"844A34")
    part("BayGlow")
    for s in [-1,1]:
        for j in [-1,1]:ball((s*1.554,.763,j*1.013),(.133,.165,.133),"FFE787",powr=.659,res=10)
    part("BayFar")
    for z in [-31,-18]:
        for i in range(-6,7):
            h=r(1.334,4.86) if z==-31 else r(.686,1.66)
            ball((i*4,-2,z),(r(4.64,6.57),h+2,3.47),pick(["648ACA","477CBA","5977AA"] if z==-31 else ["498DA2","458E8E","448389"]),res=20)
    for x in [-8.4,7.6]:
        ball((x,-.393,-9.72),(5.127,1.52,3.373),"57988B",res=20)
        s=np.sign(x)
        for j in range(15):
            u=s*r(3.4,8.2)
            fir(u,r(.21,.56),r(-11,-8.9),r(.427,1.263)*(1 if abs(u)>4.85 else .685))
    part("BayMoon")
    # Closed, bevelled crescent. Offset inner circle determined from the two tip intersections.
    n=54
    def arc_points():
        a=np.linspace(pi*.279,pi*1.721,n)
        outer=np.stack([np.cos(a),np.sin(a)],axis=1)
        rr=np.linalg.norm(outer[0,:]-[.46,0])
        angle=math.atan2(outer[0,1],outer[0,0]-.46)
        b=np.linspace(angle,2*pi-angle,n)
        inner=np.stack([.46+rr*np.cos(b),rr*np.sin(b)],axis=1)
        return outer,inner
    a,b=arc_points()
    def moon():
        pts=[];cols=[];faces=[]
        for i in range(n):
            for j in range(14):
                theta=2*pi*j/14
                w=.5+.5*cos(theta)
                pt=a[i]*w+b[i]*(1-w)
                z=sin(theta)*np.linalg.norm(a[i]-b[i])*.52
                pts.append([pt[0],pt[1],z])
                cols.append(rgb("FFE789")*(.847+.213*w+.093*max(z,0.)))
        p=np.array(pts)@rotation(z=24).T*1.018+[-1.948,4.846,-11.57]
        mesh(p,grid(n-1,14),np.array(cols))
    moon()
    def star(p,s,angle,col):
        a=np.arange(10)*pi/5+angle
        rad=np.where(np.arange(10)%2==0,1,.587)
        rim=np.column_stack([np.sin(a)*rad,np.cos(a)*rad,np.zeros(10)])
        v=np.concatenate([rim,[[0,0,.48],[0,0,-.48]]])
        f=np.array([[10,(i+1)%10,i] for i in range(10)]+[[11,i,(i+1)%10] for i in range(10)])
        mesh(v*s+p,f,col)
    for x,y,z,size in [(1.936,4.953,-10,.208),(2.49,4.623,-10,.093),(-1.44,4.84,-11,.143),(-.993,5.18,-11,.068),(1.505,4.711,-9,.08)]:
        star((x,y,z),size,r(-.61,.61),"FFE592")
    part("BayStars")
    for i in range(210):
        x=r(-8.5,8.5);z=r(-14.33,6.4)
        if x*x+z*z<4.763:continue
        if z>1.77 and abs(x)>2:continue
        h=r(-.196,-.11)
        size=r(.041,.148)
        star((x,h,z),size,r(-.8,.8),pick(["FFF190","7EFFF1","B6FF73","FFCE4B","FFE46B"]))
    for i in range(20):
        s=pick([-1,1])
        star((s*r(1.375,2.43),r(-.056,.716),r(-4.3,-1.86)),r(.041,.123),r(-.55,.55),pick(["FFF190","8DFFD9","FFE673"]))
    part("BayGarden")
    for j in range(34):
        x=pick([-1,1])*r(.779,1.748);z=r(1.846,3.63)
        ball((x,-.227,z),(r(.114,.326),.056,r(.095,.246)),pick(["48AD87","388E87","319781"]),res=9)
