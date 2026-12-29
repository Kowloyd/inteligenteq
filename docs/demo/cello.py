import numpy as np, scipy.signal as ss, scipy.io.wavfile as wf
sr=48000; rng=np.random.default_rng(11)
N=lambda m:440*2**((m-69)/12)
# original slow phrase in D minor: (midi, beats, new bow)
notes=[(50,2,1),(57,1.5,1),(53,.5,0),(52,1,1),(53,1,0),(57,2,1),(60,1,1),(58,1,0),(57,1,1),(53,1,0),(55,1.5,1),(53,.5,0),(52,1,1),(45,1,1),(50,3.5,1)]
beat=.72; T=sum(n[1] for n in notes)*beat; n=int((T+.3)*sr); t=np.arange(n)/sr
midi=np.zeros(n); env=np.zeros(n); vib=np.zeros(n); noise=np.zeros(n); pos=0; dyn=[.7,.85,.8,.75,.8,.95,1,.95,.9,.8,.85,.8,.75,.8,.85]
for i,(m,b,bow) in enumerate(notes):
    a=int(pos*sr); d=b*beat; e=min(n,int((pos+d)*sr)); L=e-a; x=np.arange(L)/sr
    midi[a:]=m
    att=np.clip(x/(.11 if bow else .03),0,1); shape=np.sin(att*np.pi/2)**1.3 if bow else .75+.25*att
    swell=1+.18*np.sin(np.pi*np.clip(x/d,0,1)); last=i==len(notes)-1
    nextbow=last or notes[i+1][2]; rel=np.clip((d-x)/(.9 if last else .07),0,1)**.8 if nextbow else 1
    env[a:e]=dyn[i]*shape*swell*(rel if last else (.18+.82*rel if nextbow else 1))
    vib[a:e]=np.clip((x-.18)/.35,0,1)
    if bow: noise[a:e]+=np.exp(-x/.05)*1.6
    pos+=d
env[int(T*sr):]=0
sm=lambda x,ms:ss.filtfilt(*ss.butter(2,1000/ms/2/np.pi*2/sr),x)
midi=sm(midi,28); env=np.clip(sm(env,12),0,None); vib=sm(vib,40)
drift=sm(rng.standard_normal(n),160); drift/=drift.std(); rate=5.3+.25*sm(rng.standard_normal(n),300)/.004*0.02
p=midi+vib*.21*np.sin(2*np.pi*np.cumsum(rate)/sr)+drift*.022
f=N(p); 
jit=sm(rng.standard_normal(n),2); jit/=jit.std(); ph=np.cumsum(f*(1+.0012*jit))/sr
src=np.zeros(n)
for h in range(1,70):                       # Helmholtz motion: 1/h with a bow-position comb
    amp=np.where(f*h<17000,1,0)/h*(.35+.65*abs(np.sin(np.pi*h*.115)))/(1+(h*f/5200)**2)**.5
    src+=amp*env**(1+.018*h)*np.sin(2*np.pi*h*ph+.15*np.sin(h))
w=rng.standard_normal(n); w=ss.sosfilt(ss.butter(2,[350,6500],'band',fs=sr,output='sos'),w)
slip=.35+.65*(1-(ph%1))**3                   # friction noise follows the stick-slip cycle
src+=w*env*(.014+.02*noise)*slip
def bp(x,fc,q): b,a=ss.iirpeak(fc,q,fs=sr); return ss.lfilter(b,a,x)
modes=[(98,9,.9),(176,14,.5),(203,14,.7),(285,12,.45),(345,14,.5),(430,15,.55),(520,16,.4),(610,16,.5),(735,18,.35),(870,18,.35),(1010,18,.4),(1190,16,.4),(1420,14,.45),(1700,10,.6),(2100,7,.8),(2600,6,.8),(3300,6,.45),(4300,5,.25)]
body=.32*src
for i,(fc,q,g) in enumerate(modes): body+=(1 if i%2 else -1)*g*.75*bp(src,fc,q)
body=ss.sosfilt(ss.butter(2,55,'high',fs=sr,output='sos'),body)
body=ss.sosfilt(ss.butter(1,6500,'low',fs=sr,output='sos'),body)
# The deliberately unpleasant part: three sharp resonances (body, nasal, whistle)
RES=[(176,16,2.6),(874,26,5.5),(2480,30,8.0)]
bad=body.copy()
for fc,q,g in RES: bad+=g*bp(body,fc,q)
def room(x):
    L=int(1.7*sr); tt=np.arange(L)/sr; out=[]
    for c in range(2):
        r=rng.standard_normal(L)*np.exp(-tt/.27)*(1-np.exp(-tt/.012)); r=ss.sosfilt(ss.butter(2,[140,4200],'band',fs=sr,output='sos'),r); r/=np.sqrt((r**2).sum())
        y=np.concatenate([x,np.zeros(sr)]); out.append(y+.20*ss.fftconvolve(y,r)[:len(y)])
    return np.stack(out,1)
y=room(bad); y*=.5/abs(y).max(); wf.write('in.wav',sr,(y*2**31*.999).astype(np.int32))
