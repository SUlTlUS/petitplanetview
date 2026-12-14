"""Author the drifting skiff, brass fittings, lantern, moon arch and constellations."""
from sculpt import *

def build(slab,ring,leaf):
    random.seed(7114)
    r=random.uniform
    pick=random.choice
    # The keel, deck, sheer strakes and trim share the same continuous cross section.
    part('LunaSkiff')
    def frame(t):
        return np.array([2.027*t,.316*t**4,.903*(1-t*t)**.83])
    ts=np.linspace(-1,1,49)
    def board(h0,h1,w0,w1,col):
        for s in [-1,1]:
            v=[]
            for t in ts:
                x,y,w=frame(t)
                v.extend([[x,y+h0,s*w*w0],[x,y+h1,s*w*w1]])
            a=np.arange(len(ts)-1)*2
            f=np.column_stack([a,a+1,a+3,a+3,a+2,a]).reshape(-1,3)
            mesh(np.array(v),f,col)
    for spec in [
        (-.632,-.393,.49,.796,"603636"),
        (-.393,-.356,.798,.85,"F2B451"),
        (-.356,-.203,.85,.979,"336D77"),
        (-.203,-.124,.979,.993,"52ADA5"),
        (-.124,.039,.993,1.012,"995035"),
        (.033,.083,1.012,1.03,"E9A755"),
        (.083,.101,1.03,1.017,"FFE595"),
        (.101,.09,1.017,.911,"EDB871"),
        (.09,-.011,.911,.885,"A96137")]:board(*spec)
    for j,t in enumerate(ts[:-1]):
        x,y,w=frame(t);a,b,c=frame(ts[j+1])
        mesh(np.array([[x,y,-w*.91],[x,y,w*.91],[a,b,c*.91],[a,b,-c*.91]]),
            np.array([[0,1,2],[0,2,3]]),["DA8443","E49956","DA8443","E1945A"][(j//3)%4])
        if j%3==0 and abs(t)<.82:
            for s in [-1,1]:
                ball((x,y-.048,s*w*1.013),(.021,.023,.02),"FFDA79",res=7)
        if j%3==0:
            curve([(x,y+.001,-w*.92),(x,y+.001,w*.92)],.006,"AD613A",n=5)
    for s in [-1,1]:
        # Curled prow and stern, inlaid compass ornament, two mooring posts.
        curve([(s*1.83,.218,0),(s*1.947,.354,0),(s*2.03,.477,0),(s*2.02,.51,0)],
            [.119,.093,.071,.059],"AA5536")
        ball((s*2.024,.527,0),.083,"ECA04B",res=9)
        for k in [-1,1]:
            ring((s*1.24,.042,k*.586),[(-.12,.065,.065),(.191,.06,.06),(.223,.083,.083),(.274,.079,.079),(.282,0,0)],"8D452F",steps=9)
            for h in [.118,.149,.18]:
                ring((s*1.24,.042+h,k*.586),[(-.016,.063,.063),(0,.073,.073),(.016,.068,.068)],"FFE291",steps=10)
        curve([(s*(1.24+.59*t),.239-.132*sin(t*pi)+t*.096,.59-.398*t) for t in np.linspace(0,1,14)],.021,"FFDA88",n=7)
    # Oar resting on the near side, and a second one on the far side.
    for s in [-1,1]:
        p=np.array([.766*s,.237,s*.206]);q=np.array([1.742*s,-.287,s*1.287])
        curve([p,q],[.036,.025],"CD814D",n=9)
        curve([p,p+(q-p)*.18],[.047,.048],"8E5037",n=9)
        for i in range(7):
            u=.49+.018*i;curve([p+(q-p)*u,p+(q-p)*(u+.015)],.038,"F5C76F",n=8)
        ball(q,(.322,.042,.141),"E4974C",y=-48,z=-18,res=12,powr=.68)
    def star(p,size,color,angle=0):
        a=np.arange(10)*pi/5+angle
        rad=np.where(np.arange(10)%2==0,1,.56)
        rim=np.column_stack([np.sin(a)*rad,np.cos(a)*rad,np.zeros(10)])
        v=np.concatenate([rim,[[0,0,.47],[0,0,-.47]]])
        f=np.array([[10,(i+1)%10,i] for i in range(10)]+[[11,i,(i+1)%10] for i in range(10)])
        mesh(v*size+p,f,color)
    for i in [-1,1]:
        ball((i*.055,-.103,.935),(.119,.043,.025),"EFB053",z=-i*32,res=10)
    star((0,-.144,.969),.163,"FFE581",.09)
    # Inverted bell-shaped hurricane lantern with a rope hook.
    x,y,z=-1.38,.074,-.111
    curve([(x,y,z),(x,y+.98,z),(x+.023,y+1.09,z),(x+.087,y+1.144,z),
          (x+.189,y+1.166,z),(x+.287,y+1.11,z),(x+.295,y+1.032,z)],.033,"704044")
    ring((x,y,z),[(0,.13,.13),(.057,.128,.128),(.108,.067,.067),(.241,.05,.05)],"B66C32",steps=9)
    for i in range(4):
        ring((x,.368+.044*i,z),[(0,.032,.032),(.022,.054,.054),(.044,.033,.033)],"FFE083",steps=9)
    x+=.293
    ring((x,y,z),[(.554,.068,.068),(.621,.149,.149),(.666,.138,.138)],"985330",steps=8)
    ring((x,y,z),[(.911,.171,.171),(.944,.176,.176),(1.01,.059,.059),(1.052,.029,.029)],"A85E39",steps=8)
    for s in [-1,1]:slab((x+s*.113,y+.789,z+.081),(.012,.129,.014),"583639")
    part('LunaFire')
    ball((x,y+.781,z),(.146,.157,.146),"FFE385",res=14,powr=.68)
    # Each ring joins the outer and inner arcs. A separate band on the inner wall
    # carries the flowing blue light. Face colours encode its distance to the lip.
    part('LunaArch')
    n=108
    center=np.array([.365,1.552,-15.4])
    rad=4.26;inner=3.681;offset=2.266
    a=math.acos((rad**2+offset**2-inner**2)/(2*rad*offset))
    b=math.acos((rad*math.cos(a)-offset)/inner)
    o=np.linspace(pi-a,-pi+a,n)
    h=np.linspace(pi-b,-pi+b,n)
    outer=rad*np.column_stack([np.cos(o),np.sin(o)])
    inset=inner*np.column_stack([np.cos(h),np.sin(h)])-np.array([offset,0])
    v=[];cols=[];samples=52
    for i in range(n):
        width=np.linalg.norm(outer[i]-inset[i])
        for j in range(samples):
            u=2*pi*j/samples;mix=.5+.5*cos(u)
            p=outer[i]*mix+inset[i]*(1-mix)
            v.append([p[0],p[1],sin(u)*width*.483])
            cols.append([mix,float(i)/(n-1),min(1.,width*.62)])
    v=np.array(v)@rotation(z=19).T+center
    mesh(v,grid(n-1,samples),np.array(cols))
    # A sparse stream of lit, faceted stars across the rippling water, plus shoals nearby.
    part('LunaStars')
    for i in range(540):
        z=r(-15.1,6.)
        x=r(-6.2,6.2)
        if (x/2.35)**2+z*z/1.75<1.1:continue
        scale=r(.042,.176)*(.86 if z>0 else 1)
        star((x,-.404+scale*.335+r(0,.089),z),scale,
             pick(["95EC7B","C2F969","FFE175","FFEE83","86FFF0","E4FFA7"]),r(-.71,.81))
    for i in range(22):
        s=pick([-1,1])
        x=s*r(1.036,3.9);y=r(.05,.74);z=r(-4.7,-2.16)
        star((x,y,z),r(.041,.109),pick(["FFF8A2","FFDC53","D2FF80"]),r(-.722,.61))
    part('LunaSkyLights')
    for i in range(53):
        x=r(-8.047,8.047);z=r(-21,-14.3);y=r(2.1,8.913)
        if (x-center[0])**2+(y-center[1])**2<19.9:continue
        star((x,y,z),r(.037,.16),pick(["DAF9F5","FFDA72","FFF5BB"]),r(-.62,.62))
    part('LunaBanks')
    for k in range(3):
        for i in range(-8,9):
            x=i*3.37
            w=r(2.42,5.13)
            h=r(1.,3.)+k*1.012
            z=-22-k*6
            ball((x,-1,z),(w,h,w*.8),pick([["174041","174848","1E4643"],["1B4563","0D3158"],["26337C","202C6B"]][k]),res=15)
    for i in range(86):
        x=pick([-1,1])*r(1.3,6.38);z=r(-3.7,5.6)
        if x*x+.99*z*z<5.27:continue
        ball((x,-.439,z),(r(.112,.281),.051,r(.109,.198)),pick(["247472","388A87","398E79","399D7A"]),res=9)
