"""Low-poly scenery helper shapes shared by garden, farm and lake scenes."""
from sculpt import *
r=random.uniform
pick=random.choice
tau=2*pi

def slab(p,half,col,ang=0,tilt=0,roll=0,bevel=.0):
    # Bevelled wood, stone and shingles. Separate normals for end grain and top.
    mat=rotation(tilt,ang,roll)
    dx,dy,dz=half
    if bevel>0:
        b=min(bevel,dx*.8,dy*.8)
        edge=[(-dx+b,-dy),(dx-b,-dy),(dx,-dy+b),(dx,dy-b),(dx-b,dy),(-dx+b,dy),(-dx,dy-b),(-dx,-dy+b)]
    else:edge=[(-dx,-dy),(dx,-dy),(dx,dy),(-dx,dy)]
    n=len(edge)
    a=np.array([(x,y,z) for z in [-dz,dz] for x,y in edge])
    f=[]
    for i in range(n):
        j=(i+1)%n
        f.extend([[i,j,j+n],[j+n,i+n,i]])
    for i in range(1,n-1):f.extend([[0,i+1,i],[n,i+n,n+i+1]])
    mesh(a@mat.T+p,np.array(f),col)
def ring(p,rad,col,z=0,steps=18):
    angles=np.arange(steps)*tau/steps
    v=np.array([np.stack((rx*np.cos(angles),np.ones(steps)*h,rz*np.sin(angles)),axis=1) for h,rx,rz in rad])
    mesh(v.reshape(-1,3)@rotation(z=z).T+p,grid(len(rad)-1,steps),col)
def leaf(p,w,h,col,z=0,x=0,y=0,fall=.045):
    # Rounded spatulate leaves with a bright folded midrib.
    v=np.array([[0,-.25,-.01],[-.88,.08,-.031],[-1,.56,-.045],[-.72,.91,-.064],[0,1,-.08],[.72,.91,-.064],[1,.56,-.045],[.88,.08,-.031],[0,.44,.18]])
    v[:,2]-=v[:,1]**2*fall
    v=v*np.array([w,h,w])
    f=np.array([[8,(i+1)%8,i] for i in range(8)])
    mesh(v@(rotation(y=y)@rotation(x=x,z=z)).T+p,f,np.outer(np.array([.72,.84,.965,1.06,1.12,1.05,1,.9,1.04]),rgb(col)))
def daisy(p,s,color,tilt=-30,azimuth=0,orange="FFB736"):
    p=np.array(p);a=rotation(x=tilt,y=azimuth)
    for j in range(5):
        m=a@rotation(z=j*72+11)
        v=np.array([[-.23,.11,0],[-.43,.56,.06],[-.29,.95,.16],[.02,1.0,.18],[.29,.94,.16],[.43,.56,.06],[.23,.11,0],[0,.48,-.05]])
        f=np.array([[7,(i+1)%7,i] for i in range(7)])
        mesh((v*s)@m.T+p,f,np.outer([.77,.95,1.03,1.05,1.04,.97,.83,1],rgb(color)))
    ball(p+a[:,2]*s*.056,s*.305,orange,res=6)
def boulder(p,w,h,col):
    ball(p,(w,h,w*.78),col,x=r(-12,12),y=r(-40,40),powr=.68,res=9)
def hedge(x,y,z,size=1):
    color=pick(["518F4B","51944D","3C985A","519D52"])
    ball((x,y+.19*size,z),np.array([.665,.438,.52])*size,color,res=9)
    for i in range(39):
        u=r(-1.48,1.5);a=r(0,.5*pi)
        p=(x+size*.612*sin(u)*cos(a),y+size*(.22+.41*sin(a)),z+size*.47*cos(u)*cos(a))
        leaf(p,size*.129,size*.197,pick(["78B741","7CBA53","63A745","8EC048","5FB164"]),z=r(-35,35),x=110-a*58,y=u*51)
    for i in range(5):
        a=r(-.94,.89);b=r(.45,1.363)
        pos=(x+size*.656*sin(a)*cos(b),y+size*(.28+.43*sin(b)),z+size*.548*cos(a)*cos(b))
        daisy(pos,size*r(.049,.091),pick(["FFFADE","FFF6CC","FFCFD0"]),r(-35,0),r(-32,32))
def fir(x,y,z,size=1,near=False):
    def P(a,b,c):return np.array((x+a*size,y+b*size,z+c*size))
    ring([x,y,z],np.array([(-.15,.29,.29),(.14,.223,.21),(.87,.164,.161),(1.87,.089,.08)])*size,"82553A",steps=9)
    for j in range(4):
        w=.881-j*.138
        h=.586+.437*j
        col=["237052","308254","3C9555","51A556"][j]
        ball(P(0,h+.403,0),np.array([w,.6,w])*size,col,taper=.44,res=11)
        for i in range(18 if near else 11):
            a=(i*2.4+j*.3)
            for layer in range(2 if near else 1):
                b=h+.33+layer*.209+r(-.078,.079)
                d=w*(.858-layer*.14)
                p=P(sin(a)*d,b,cos(a)*d)
                leaf(p,size*w*.267,size*r(.328,.514),pick([col,"489B61","3D8D4E","469C56"]),z=r(-18,18),x=148,y=a*57.2958)
def broadleaf(x,y,z,s):
    ring((x,y,z),np.array([(-.15,.325,.325),(.16,.232,.22),(.675,.147,.163),(1.52,.202,.195)])*s,"906241",steps=10)
    for j in range(3):
        w=s*(1.052-j*.194)
        h=y+s*(1.365+j*.455)
        ball((x,h,z),(w,s*.647,w),"58983B",taper=.317,res=14)
        for i in range(46):
            a=i*2.4;c=r(-.013,.95);d=w*.977*cos(c)
            p=(x+d*sin(a),h+s*(sin(c)*.612),z+d*cos(a))
            leaf(p,.163*s,r(.264,.49)*s,pick(["80B930","91C83C","A7CD38","6CBA36","80B741"]),x=136-c*42,y=a*57.2958,z=r(-24,24))
        if j==2:
            for i in range(24):
                a=i*2.4;d=w*r(.029,.68)
                leaf((x+d*sin(a),h+s*.56,z+d*cos(a)),.151*s,.37*s,"A1CB38",x=97,y=a*57.2958,z=r(-24,24))
