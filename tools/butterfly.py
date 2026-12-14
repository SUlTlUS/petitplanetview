"""Hand-built butterfly for the finger-perch gesture. Wings hinge along the abdomen."""
from sculpt import *
begin()
part("Thorax")
dark='272045'
ball((0,.065,0),(.017,.072,.017),dark,x=-6,res=10)
ball((0,.112,.006),(.024,.023,.023),'4C3453',res=10)
for s in [-1,1]:
    arc((0,.114,.003),(.016*s,.161,.004),(.054*s,.166,.007),.004,dark)
    ball((.054*s,.166,.007),.009,'FFDB58',res=6)
    for j in range(3):
        curve([(0,.042+j*.018,0),(.019*s,.022+j*.005,.013*j),(.022*s,.0,.013*j+.015)],.0035,dark,n=5)
for s in [-1,1]:
    part('Wing'+str(s))
    def panel(xy,col,depth):
        xy=np.array(xy)
        d=np.ones((len(xy),1))*depth
        p=np.hstack([xy*[s,1],d])
        v=np.vstack([p,np.mean(p,axis=0)])
        mesh(v,np.array([[len(p),i,(i+1)%len(p)] for i in range(len(p))]),col)
    fore=[(.009,.073),(.039,.151),(.128,.242),(.201,.274),(.222,.259),(.215,.165),(.168,.108),(.089,.084)]
    hind=[(.01,.05),(.054,.011),(.117,-.034),(.135,-.014),(.161,-.019),(.18,.009),(.182,.059),(.139,.10),(.015,.083)]
    panel(fore,dark,0)
    panel(hind,dark,0)
    for d in [-1,1]:
        panel([(.02,.079),(.073,.159),(.16,.223),(.181,.16),(.153,.124),(.08,.097)],'58E2FF',d*.002)
        panel([(.024,.057),(.105,.003),(.144,.019),(.15,.073),(.084,.082)],'42BDE8',d*.002)
        panel([(.022,.083),(.053,.142),(.119,.201),(.084,.12)],'FDF4AF',d*.003)
        panel([(.025,.054),(.089,.035),(.119,.055),(.072,.075)],'97FFF0',d*.003)
    for x,y,z in [(.191,.239,.014),(.155,.231,.009),(.201,.199,.009),(.117,-.014,.009),(.149,.005,.008),(.163,.037,.007)]:
        ball((x*s,y,0),(z,z,.007),'FFFAD3',res=7)
save("butterfly",False)
