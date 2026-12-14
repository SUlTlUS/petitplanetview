"""Author the harvest field. The four sails share a pivot at the mill's axle."""
from plants import *

random.seed(7585)
begin()
part('FarmFar')
for row,z in enumerate([-37,-25,-15,-11]):
    for j in range(-5,6):
        x=j*(5.15 if row<2 else 3.7)+r(-.7,.7)
        width=r(4.,6.5) if row<2 else r(3.5,4.7)
        ht=r(2.6,6.3) if row==0 else r(1.6,3.5) if row==1 else r(.9,2.1) if row==2 else r(.53,1.48)
        shade=pick([['4787A1','469D94'],['68AF82','71C28D'],['90B443','79A542'],['DDB441','D7BB53']][row])
        ball((x,-1.57,z),(width,ht+1.57,2.9),shade,res=14)
for i in range(-16,17):
    x=i*.858
    h=r(.61,1.52)
    ball((x,h*.46+.945,-9.47-r(0,.8)),(.403,h,.455),pick(['5DAB48','3C9557','91AD37']),res=8,taper=.261)
for s in [-1,1]:
    for i in range(7):
        fir(s*(3.36+i*.897),.09,r(-9.12,-7.5),r(.68,1.457))
# A tapered limestone mill, a red tiled cap, arched window, and timber gallery.
cx,cz=-1.853,-7.95
part('FarmMill')
def P(x,y,z):return (cx+x,y,cz+z)
def rim(h,w,rise,color,r2=None):
    r2=w if r2 is None else r2
    ring(P(0,h,0),[(0,w,w),(rise,r2,r2)],color,steps=24)
rim(-.1,1.,3.39,'FFF0BF',.674)
rim(.41,1.009,.17,'DDA454',.982)
rim(2.84,.736,.156,'985839')
rim(2.97,.843,.137,'B9673F')
for i in range(6):
    w=.99-i*.163
    rim(3.084+.179*i,w,.2,pick(['D15C3E','E16241','D56041']),w-.206)
ball(P(0,4.22,0),.112,'FFB837',res=9)
slab(P(0,4.461,0),(.024,.265,.024),'854931')
slab(P(.218,4.57,-.003),(.214,.097,.015),'F26336',roll=3,bevel=.028)
rim(1.635,1.083,.134,'945236')
for side in [-1,1]:
    for j in range(4):
        a=radians(side*(j*25+13))
        x,z=sin(a),cos(a)
        slab(P(x*1.062,1.899,z*1.062),(.037,.238,.037),'AE612D')
        if j in [0,2]:
            slab(P(x*.887,2.28,z*.887),(.124,.236,.064),'A65736',ang=side*(j*25+13),bevel=.109)
rim(2.081,1.121,.065,'D68948')
slab(P(0,1.05,1.005),(.279,.478,.044),'874030',bevel=.191)
slab(P(0,1.05,1.055),(.218,.421,.038),'47A799',bevel=.159)
part('GlowBarn')
for side in [-1,1]:
    for j in (0,2):
        angle=side*(j*25+13)
        slab(P(.927*sin(radians(angle)),2.28,.927*cos(radians(angle))),
             (.087,.192,.049),'FFEF99',ang=angle,bevel=.073)
slab(P(0,1.265,1.109),(.082,.09,.02),'FFEF99',bevel=.061)
pivot=P(0,3.075,1.32)
part('FarmBlades',pivot)
for j in range(4):
    a=90*j+14
    def sail(x,y,z,w,h,d,col,b=.015):
        p=rotation(z=a)@[x,y,z]+np.array(pivot)
        slab(p,(w,h,d),col,roll=a,bevel=b)
    sail(0,.792,0,.046,.819,.047,'81452E')
    sail(.162,.999,-.026,.15,.561,.019,'FFF2CB')
    for i in range(5):
        sail(.155,.449+i*.273,.009,.169,.017,.025,'C68542',.006)
    sail(.323,1.001,-.002,.019,.577,.02,'985331')
    sail(.174,1.512,-.001,.134,.054,.018,'EAA04B')
ball(pivot,(.201,.201,.146),'69351F',res=15)
ball(P(0,3.075,1.449),.113,'FFBF47',res=13)
# Orchard and terraces.
part('Trees')
for x,z,s in [(3.3,-5.11,1.24),(-4.151,-4.772,1.1),(5.65,-5.245,1.16),(-6.845,-5.6,1.02),(8.63,-6.245,1.27)]:
    broadleaf(x,0,z,s)
    for i in range(16):
        a=r(-1.49,1.49)
        h=r(1.04,2.52)
        d=s*(1.13-(h-1.07)*.272)
        ball((x+d*sin(a),h*s,z+d*cos(a)),.098*s,pick(['FF6524','FA8040','FFAD36']),res=8)
part('Hedges')
for i in range(21):
    hedge((i-10)*.881,0,r(-6.93,-5.72),r(.75,1.48))
part('FarmRail')
for x,z in [(j*.418,-3.672+.13*cos(j*.331)) for j in range(-14,15)]:
    slab((x,.376,z),(.114,.42,.055),pick(['D88D3C','E9A348','F9BD61']),roll=r(-2,2),bevel=.098)
    ball((x,.46,z+.056),.021,'855B34',res=6)
for h in [.214,.47]:
    slab((0,h,-3.644),(6.62,.063,.04),'BE7734')
# Two strings of bulb lights meet between the tall trellis posts.
for s in (-1,1):
    slab((2.52*s,1.29,-3.571),(.048,1.295,.044),'9D632D',bevel=.021)
    slab((4.94*s,1.21,-3.613),(.052,1.241,.051),'9D632D',bevel=.021)
def stringPoint(k,j):
    x=(k+j)*2.455
    return (x,2.541-.447*sin(j*pi),-3.481)
for k in range(-2,2):
    curve([stringPoint(k,j/20) for j in range(21)],.009,'794D23',5)
    for i in range(7):
        x,y,z=stringPoint(k,(i+.5)/7)
        slab((x,y-.025,z),(.027,.049,.024),'72441C')
part('GlowBulbs')
for k in range(-2,2):
    for i in range(7):
        x,y,z=stringPoint(k,(i+.5)/7)
        ball((x,y-.115,z),(.062,.079,.062),'FFDF7C',res=8)
# A wooden farm crate with a diagonal batten and iron corner nails.
def crate(x,y,z):
    for i in range(3):
        for s in [-1,1]:
            slab((x,y+.095+i*.177,z+s*.367),(.519,.076,.032),['BD702F','D58738','DE8F46'][i],bevel=.018)
            slab((x+s*.528,y+.095+i*.177,z),(.031,.076,.387),'AA612A')
    for s in [-1,1]:
        slab((x+s*.47,y+.279,z+.398),(.04,.278,.031),'EFAC56',bevel=.008)
        for j in [.09,.477]:ball((x+s*.47,y+j,z+.43),.016,'6B4A35',res=6)
    slab((x,y+.263,z+.398),(.491,.044,.031),'EFAD5A',roll=24.3,bevel=.013)
part("FarmCrate")
crate(1.739,.0,-1.17)
part('FarmCrop')
def gourd(x,y,z,s,red=False):
    # Vary radius around a continuous surface. Creases have darker flesh.
    m,n=10,40
    a,b=np.meshgrid(np.linspace(-pi/2,pi/2,m+1),np.arange(n)*tau/n,indexing='ij')
    h=np.sin(a)
    rib=np.cos((5 if red else 8)*b)
    width=np.cos(a)**.731*(.937+(.036 if red else .071)*rib)*(1.-.092*h)
    top=.793*h-.097*h**9
    p=np.array([x,y+.691*s,z])
    v=np.stack([width*np.cos(b),top,width*np.sin(b)],-1).reshape(-1,3)*s+p
    base=rgb('FF572C' if red else pick(['FF9728','FFA125','FF8821']))
    col=(.921+.069*rib+.112*h).reshape(-1,1)*base
    mesh(v,grid(m,n),col)
    for i in range(7):
        angle=i*tau/7
        leaf(p+np.array([0,.691*s,0]),s*.201,s*.56,pick(['468C21','77AC27','91C93D']),x=r(46,72),y=i*360/7)
    curve(p+np.array([[0,.69,0],[.014,.953,0],[.19,1.163,.04]])*s,np.array([.103,.08,.053])*s,'568120',7)
    for j in range(6):
        a=j*tau/6
        leaf([x+sin(a)*s*.77,y+.048,z+cos(a)*s*.77],s*.321,s*.562,pick(['4B8C2A','76A82B','659E28']),x=69,y=j*60)
gourd(-1.515,.008,-.616,.635,True)
gourd(-1.852,.022,.103,.39)
gourd(1.314,.004,-.592,.362)
for i in range(4):
    gourd(1.519+(i%2)*.432,.446,-1.338+i//2*.319,.242,red=i%2==0)
for x in [-3.286,-2.624,2.661,3.39]:
    for i in range(4):gourd(x,0,-2.39+i*.838,r(.25,.402),red=i%3==1)
part('FarmFlowers')
def sunflower(x,z,s):
    # Tapered stalk, heart-shaped leaves, two rings of golden petals.
    p=np.array([x,1.574*s,z])
    q=np.array([x,.768*s,z-.064])
    curve([[x,0,z],q,p],np.array([.046,.036,.026])*s,'6E9D29',7)
    for i in range(4):
        leaf([x,(i*.204+.403)*s,z-.046],s*.147,s*.426,pick(['5FA233','72B445','91C73C']),
             z=(-1)**i*56,y=r(-42,32),x=r(23,84))
    rot=rotation(x=r(-21,4),y=r(-29,28),z=r(-27,26))
    for i in range(14):
        col='FFD643' if i%2 else 'FCA81C'
        forw=np.array([0,0,.028*(i%2)])
        leaf(p+forw*s,.084*s,.343*s,col,z=i*360/14,x=-7)
    ball(p+rot[:,2]*.044*s,np.array([.171,.168,.076])*s,'924222',res=10)
    for i in range(8):
        a=tau*i/8
        ball(p+np.array([.114*cos(a),.114*sin(a),.099])*s,.021*s,'EB9D33',res=6)
for x,z,h in [(1.621,-2.041,1.31),(2.104,-2.456,1.072),(1.209,-2.78,.96),(-1.872,-1.985,1.068),(-1.325,-2.337,.862),(-2.24,-2.583,1.251)]:sunflower(x,z,h)
for s in [-1,1]:
    for i in range(7):sunflower(s*(2.821+i*.633),r(-3.13,-2.575),r(.727,1.295))
# Corn cobs and leaves behind the pickets.
part('FarmCorn')
for j in range(33):
    x=(j-16)*.382
    z=-4.064+.13*cos(j*.47)
    s=r(.65,1.11)
    slab((x,s*.697,z),(.022,s*.716,.022),'639426')
    ball((x+.061,.928*s,z+.075),(.122,.241*s,.122),pick(['FFBA0F','FFDA33']),z=-21,res=8)
    for i in range(6):
        leaf([x,(i*.143+.224)*s,z+.022],.148,.463*s,pick(['64A526','6E9825','A0C440']),z=(-1)**i*51,x=21,y=r(-29,22))
    for j in range(-1,2):
        leaf((x,1.37*s,z),.039,.212,'EBB427',z=j*35)
part('Grass')
for j in range(520):
    s=pick([-1,1]);x=s*r(1.084,4.671);z=r(-3.652,5.6)
    h=r(.106,.293)
    for i in [-1,1]:
        leaf((x,.03,z),.058,h,pick(['69AC3D','90BD37','6CA724']),z=i*41,x=r(11,63))
    if r(0,1)<.185:
        daisy((x,h*.575,z),r(.068,.105),pick(['FFF3C9','FFFFF2','FCA953','F28453']),r(-45,0))
for x,z,s in [(1.182,.839,.273),(-1.104,1.65,.239),(1.621,2.117,.406),(-1.354,3.253,.39),(1.074,4.117,.286),(-1.471,4.65,.35)]:
    for i in range(8):
        leaf((x,.054,z),s*.43,s,pick(['71AC29','95C935','629D2C']),x=r(32,77),y=i*45)
    ball((x,.189,z),(.199,.191,.197),pick(['FFBF1E','FDD337']),res=12)
    for i in range(5):leaf((x,.343,z),.079,.166,'64991E',x=53,y=i*72)
save("farm",False)
