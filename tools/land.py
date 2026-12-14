"""Author the diorama in metres. Geometry is grouped by shader behaviour, not by prop."""
from plants import *
from sculpt import *
random.seed(127)
r=random.uniform
pick=random.choice
tau=2*pi
begin()
# Depth layers and grassy terrace lips. A creek splits the upper terrace.
part("Hills")
for z in [-33,-21,-13]:
    for i in range(-6,7):
        h=r(2.37,5.25) if z==-33 else r(1.37,3.4) if z==-21 else r(.74,1.87)
        ball((i*5,-2,z),(r(4.9,7),h+2,3.55),pick(["53A1A0","63AEA1","57A79B"] if z==-33 else ["67BE61","8AC24F","6AB168"]),powr=.87,res=18)
part("Earth")
for x,z,w,h in [(-7.4,-8.84,4.05,1.3),(.92,-9.27,3.23,1.47),(8,-9.3,4.12,1.8),(-6.2,-5.88,2.87,.65),(.43,-6.4,2.84,.66)]:
    slab((x,h*.5-.06,z),(w,h*.5,1.31),"C88A51",bevel=.21)
    slab((x,h-.09,z+.02),(w+.048,.122,1.36),"ACCF5A",bevel=.086)
    for i in range(33):
        q=x+r(-w+.08,w-.08)
        ball((q,h-.158,z+1.344),(r(.08,.175),r(.028,.103),.043),pick(["71B353","8DC743","95C638"]),res=7)
    for i in range(9):
        q=x+r(-w+.1,w-.1)
        boulder((q,h-.29,z+1.33),r(.04,.095),r(.03,.07),"ECBE7A")
part("Water")
for x,z,w,h in [(-2.82,-7.44,.536,1.54),(-2.859,-4.51,.46,.72)]:
    slab((x,h*.5,z),(w,h*.5,.072),"46CAC8",bevel=.032)
    slab((x,h-.006,z-.757),(w,.036,.806),"69DCDA")
    for i in range(17):
        ball((x+r(-w,w),max(.048,h-.816),z+.15),(.12,r(.055,.108),.12),"D6FFFD",res=7)
ball((-3.05,.012,-4.492),(1.562,.018,1.073),"5ED9C5",res=22)
part("Trees")
for i in range(27):
    x=i*1.12-14.56
    fir(x,.68,r(-12.5,-10),r(.36,.93))
for x,z,s in [(-4.29,-8.1,.99),(4.25,-7.45,1.01),(6.13,-6.3,1.34),(-5.36,-5.7,.84),(-1.53,-8.18,.57),(1.64,-8.89,.67),(-7.68,-6.1,.93)]:fir(x,.67,z,s,True)
broadleaf(-2.52,0,-3.21,1.295)
broadleaf(3.64,0,-4.476,1.32)
for x in [-5.4,-6.7,5.2,7.9]:broadleaf(x,0,-3.57,r(.86,1.29))
part("House")
# A gabled guest cottage with fascia trim, staggered roof courses, dormer and lantern.
ox=2.106;oz=-5.54
def home(a,b,c):return (ox+a,b,oz+c)
def panel(a,b,c,w,h,d,color,z=0,bevel=.0):slab(home(a,b,c),(w,h,d),color,roll=z,bevel=bevel)
timber="925735";beech="EDC287";white="FFF1CB"
panel(0,.712,0,1.02,.742,.963,"FFDC9F",bevel=.055)
panel(0,.116,0,1.061,.147,.985,"AC7E61",bevel=.07)
panel(0,1.57,0,.745,.745,.949,"FFE3AA",45)
panel(0,1.374,.963,1.082,.052,.056,timber)
for side in [-1,1]:
    panel(side*.949,.769,.97,.06,.69,.06,timber)
    panel(side*.585,1.916,0,.875,.095,1.202,timber,-side*45)
    panel(side*.582,1.935,1.21,.902,.055,.065,beech,-side*45)
    for j in range(6):
        a=.107+j*.198
        for i in range(9):
            front=1.11-(i+.5*(j%2))*.27
            panel(side*a,2.62-a,front,.193,.086,.134,pick(["EEA52E","FFC347","FCB02F","F8AF34"]),-side*41,.052)
panel(0,2.672,0,.116,.092,0.968,"CE7133",bevel=.06)
panel(.682,2.34,-.43,.146,.431,.159,"9A5D42")
panel(.682,2.751,-.43,.191,.095,.204,"E39D66",bevel=.034)
panel(.682,2.851,-.43,.143,.045,.156,"533E37")
panel(-.293,.684,1.012,.343,.663,.054,timber,bevel=.18)
panel(-.293,.654,1.078,.275,.602,.036,"449980",bevel=.146)
for j in range(5):panel(-.5+j*.106,.467,1.117,.009,.35,.009,"38836B")
panel(-.298,.152,1.185,.474,.063,.236,"CA9460",bevel=.054)
ball(home(-.489,.595,1.157),.046,"FFB742",res=10)
def window(x,h,w):
    panel(x,h,1.021,w+.04,w+.04,.069,timber,bevel=.087)
    panel(x,h,1.102,.014,w,.03,white)
    panel(x,h,1.102,w,.014,.03,white)
    panel(x,h-w-.033,1.123,w+.067,.033,.088,beech)
window(.514,.827,.253);window(0,1.788,.191)
part("Glow")
for x,h,w in [(.514,.827,.251),(0,1.788,.19),(-.291,1,.149)]:
    panel(x,h,1.087,w,w,.021,"FFE38C",bevel=.06)
part("Fence")
for s in [-1,1]:
    for i in range(14):
        x=s*(1.19+i*.393);z=-2.467+abs(x)*.148
        col=pick(["E3AC65","ECC180","D7A264"])
        slab((x,.346,z),(.117,.361,.047),col,roll=r(-2.1,2.4),bevel=.089)
        for h in [.199,.466]:ball((x,h,z+.051),.017,"9F6644",res=6)
    for h in [.194,.473]:
        slab((s*3.83,h,-1.992),(2.77,.068,.066),"BF8353",ang=-s*8.4)
# Field station and an old bronze lantern at the edge of the frame
for x,z,size in [(-1.724,-1.36,1.075),(3.57,-1.85,.94)]:
    def pole(y):return (x,y*size,z)
    ring(pole(0),np.array([(-.06,.142,.142),(.16,.126,.126),(.185,.068,.068),(1.19,.061,.061),(1.21,.17,.17),(1.269,.173,.173)])*size,"945733",steps=10)
    ring(pole(1.621),np.array([(-.021,.245,.245),(.009,.262,.262),(.121,.102,.102),(.152,.053,.053),(.197,.023,.023)])*size,"946138",steps=8)
    for s in [-1,1]:
        slab((x+s*.145*size,1.449*size,z+.108*size),(.015,.197,.015),"794D35",roll=-s*6)
    part("Glow"+str(x))
    ball(pole(1.436),np.array([.16,.223,.16])*size,"FFDE76",powr=.68,res=9)
    part("Post"+str(x))
part("Hedges")
for s in [-1,1]:
    for i in range(11):
        x=s*(.93+i*.581)
        hedge(x,0,r(-3.36,-2.68),r(.75,1.39))
        if i>0:hedge(x,0,r(-1.74,-1.25),r(.459,.858))
        if i>2:hedge(x,0,r(-.05,.9),r(.7,1.21))
for i in range(34):
    x=pick([-1,1])*r(1.4,5.6);z=r(-2.89,1.75)
    boulder((x,.061,z),r(.136,.259),r(.084,.286),pick(["AA956E","DDC391","AFA484"]))
part("Grass")
# Crescent-shaped bed of cosmos and meadow daisies.
for i in range(1260):
    x=r(-4.9,4.9);z=r(-3,6.7)
    if abs(x)<1.021 and -.88<z<1.8:continue
    if abs(x+.72)<.84 and z>0 and 1.6<z<4.32 and r(0,1)<.90:continue
    size=r(.41,1.13)
    if z>1.55:size*=1.18
    for side in [-1,1]:
        leaf((x,.009,z),size*r(.033,.059),size*r(.082,.254),pick(["549D37","67AC31","70B239","85B936","AECF50"]),z=side*r(13,55),x=r(-24,23),y=r(-42,42))
    if r(0,1)<.216 and (abs(x)>.967 or z>1.96):
        h=r(.159,.396)*size
        col=pick(["FFFCDE","FFB650","FFFEEC","FF8F80","FFE165","FFD9DF"])
        slab((x,h/2,z),(.01,h/2,.01),"78A432")
        daisy((x,h,z),r(.078,.163)*size,col,r(-51,7),r(-44,44))
for i in range(110):
    x=r(-2.75,2.75);z=r(-1.78,3.75)
    if abs(x)<.87 and abs(z)<1.1:continue
    if z>1.28 and x<.39:continue
    for a in range(3):
        leaf((x,.02,z),.033,r(.055,.116),pick(["C9DB5F","8FBA36","86BF39"]),z=120*a,x=-64)

save("island",False)
# Separate assets keep off-screen scenery out of the wallpaper's GPU memory.
import bay
begin()
bay.build(slab,ring,leaf,fir)
save("bay",False)
import moon
begin()
moon.build(slab,ring,leaf)
save("moon",False)
