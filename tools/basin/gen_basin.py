"""Generate the ocean basin tables pasted into src/basin.cpp.

Smooth hand-placed wall and floor profiles plus layered fixed-seed offsets (smoothstep value
noise) give natural cliffs, outcrops and bays. Keys are evenly spaced so the simulation can look
them up in constant time. Run: python -I tools/basin/gen_basin.py  (needs numpy); paste the three
arrays over the ones in src/basin.cpp. The last line reports width and floor checks.
"""
import numpy as np
rng=np.random.default_rng(20261206)
L=[(.00,.000),(.05,.003),(.12,.011),(.20,.021),(.27,.038),(.34,.049),(.42,.072),(.50,.084),(.57,.109),(.64,.128),(.70,.166),(.76,.205),(.81,.252),(.86,.304),(.90,.337),(.94,.356),(1.0,.371)]
R=[(.00,1.00),(.06,.996),(.13,.986),(.19,.979),(.26,.963),(.33,.955),(.40,.931),(.47,.921),(.55,.896),(.62,.872),(.68,.851),(.74,.808),(.80,.774),(.85,.722),(.89,.688),(.93,.664),(1.0,.641)]
F=[(.340,.925),(.372,.936),(.395,.958),(.420,.972),(.450,.985),(.480,.978),(.510,.992),(.540,.986),(.570,.990),(.600,.972),(.625,.955),(.641,.936),(.660,.925)]
def interp(t,k): return np.interp(t,[a for a,_ in k],[b for _,b in k])
def fractal(n,amps,cells):
    out=np.zeros(n)
    for a,c in zip(amps,cells):
        pts=rng.uniform(-1,1,c+2); xs=np.linspace(0,1,c+2)
        t=np.linspace(0,1,n); 
        # cosine-free smooth interpolation (smoothstep) between random points
        idx=np.minimum((t*(c+1)).astype(int),c); f=t*(c+1)-idx; s=f*f*(3-2*f)
        out+=a*(pts[idx]+(pts[idx+1]-pts[idx])*s)
    return out
n=97
d=np.linspace(0,1,n)
# Irregularity grows with depth: gentle cliffs near the surface, rugged outcrops below.
grow=.35+.65*np.clip(d/.6,0,1)
lw=interp(d,L)+grow*fractal(n,[.016,.007,.0025],[7,19,47])
rw=interp(d,R)+grow*fractal(n,[.016,.007,.0025],[7,19,47])
lw[0]=0; rw[0]=1
lw=np.clip(lw,0,None); rw=np.clip(rw,None,1)
lw[d<.04]=np.minimum(lw[d<.04],.004); rw[d<.04]=np.maximum(rw[d<.04],.996)
assert (rw-lw).min()>.25, (rw-lw).min()
m=41; x=np.linspace(.335,.665,m)
fl=interp(x,F)+fractal(m,[.007,.003],[6,15]); fl=np.minimum(fl,.995)
def fmt(name,keys,vals):
    items=[f"Knot{{{k:.4f}F, {v:.4f}F}}" for k,v in zip(keys,vals)]
    lines=[]; 
    for i in range(0,len(items),4): lines.append("    "+", ".join(items[i:i+4])+",")
    return f"constexpr std::array {name}{{\n"+"\n".join(lines)+"\n};"
print(fmt("left_wall",d,lw)); print(fmt("right_wall",d,rw)); print(fmt("floor_line",x,fl))
print("// min width", (rw-lw).min(), "width at .95", np.interp(.95,d,rw)-np.interp(.95,d,lw), "floor min/max", fl.min(), fl.max())
