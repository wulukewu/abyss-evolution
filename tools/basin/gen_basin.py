"""Generate the ocean basin tables pasted into src/basin.cpp.

Smooth hand-placed wall and floor profiles plus layered fixed-seed offsets (smoothstep value
noise) give natural cliffs, outcrops and bays. Keys are evenly spaced so the simulation can look
them up in constant time. Run: python -I tools/basin/gen_basin.py  (needs numpy); paste the three
arrays over the ones in src/basin.cpp. The last line reports width and floor checks.
"""
import numpy as np
rng=np.random.default_rng(20261206)
# Upper basin: walls close in through the twilight zone and slope into a canyon mouth at 76% depth.
L=[(.00,.000),(.05,.003),(.12,.011),(.20,.021),(.27,.038),(.34,.049),(.42,.072),(.50,.084),(.57,.109),(.62,.130),(.66,.165),(.70,.215),(.74,.270),(.76,.300)]
R=[(.00,1.00),(.06,.996),(.13,.986),(.19,.979),(.26,.963),(.33,.955),(.40,.931),(.47,.921),(.55,.896),(.62,.872),(.66,.835),(.70,.785),(.74,.730),(.76,.700)]
# Abyss canyon below the mouth: centre and half width (x fractions) per depth; it winds left,
# right and back so reaching the Leviathan's arena at the bottom takes a real descent.
C=[(.76,.500,.200),(.80,.490,.150),(.85,.320,.165),(.905,.640,.200),(.94,.430,.175),(.97,.465,.130),(1.0,.460,.115)]
def interp(t,k): return np.interp(t,[a for a,*_ in k],[b for _,b,*_ in k])
def fractal(n,amps,cells):
    out=np.zeros(n)
    for a,c in zip(amps,cells):
        pts=rng.uniform(-1,1,c+2)
        t=np.linspace(0,1,n)
        idx=np.minimum((t*(c+1)).astype(int),c); f=t*(c+1)-idx; s=f*f*(3-2*f)
        out+=a*(pts[idx]+(pts[idx+1]-pts[idx])*s)
    return out
n=641
d=np.linspace(0,1,n)
canyon=d>=.76
def eased(t,keys,vals):
    """Smoothstep between knots: zero slope at each knot, so canyon bends are rounded."""
    keys=np.asarray(keys); vals=np.asarray(vals)
    i=np.clip(np.searchsorted(keys,t,side='right')-1,0,len(keys)-2)
    f=np.clip((t-keys[i])/(keys[i+1]-keys[i]),0,1); f=f*f*(3-2*f)
    return vals[i]+(vals[i+1]-vals[i])*f
cx=eased(d,[a for a,_,_ in C],[b for _,b,_ in C]); hw=eased(d,[a for a,_,_ in C],[c for _,_,c in C])
lw=np.where(canyon,cx-hw,interp(d,L)); rw=np.where(canyon,cx+hw,interp(d,R))
# Irregularity grows with depth (gentle cliffs near the surface) and stays modest in the canyon.
grow=np.where(canyon,.55,.35+.65*np.clip(d/.6,0,1))
lw=lw+grow*fractal(n,[.016,.007,.0025],[9,27,71]); rw=rw+grow*fractal(n,[.016,.007,.0025],[9,27,71])
lw[0]=0; rw[0]=1
lw=np.clip(lw,0,None); rw=np.clip(rw,None,1)
lw[d<.04]=np.minimum(lw[d<.04],.004); rw[d<.04]=np.maximum(rw[d<.04],.996)
assert (rw-lw).min()>.18, (rw-lw).min()
m=161; x=np.linspace(.30,.62,m)
# Arena floor: deepest near the lair, rising toward the canyon walls.
fl=.982+.010*np.cos((x-.45)/.17*np.pi/2)**2-.03*((x-.45)/.17)**2+fractal(m,[.005,.002],[6,15]); fl=np.minimum(fl,.995)
def fmt(name,keys,vals):
    items=[f"Knot{{{k:.4f}F, {v:.4f}F}}" for k,v in zip(keys,vals)]
    lines=[]
    for i in range(0,len(items),4): lines.append("    "+", ".join(items[i:i+4])+",")
    return f"constexpr std::array {name}{{\n"+"\n".join(lines)+"\n};"
print(fmt("left_wall",d,lw)); print(fmt("right_wall",d,rw)); print(fmt("floor_line",x,fl))
# Perpendicular canyon thickness (world units, 20000 x 16000) as a sanity check.
W,H=20000,16000
mid=(lw+rw)/2; slope=np.gradient(mid*W,d*H)
thick=(rw-lw)*W/np.sqrt(1+slope**2)
print("// min width", (rw-lw).min(), "min canyon thickness", thick[canyon].min(), "lair x", np.interp(.955,d,mid), "floor", fl.min(), fl.max())
