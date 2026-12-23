import numpy as np, sys
from scipy.signal import butter, sosfilt, find_peaks
SR=48000
def load(p): return np.fromfile(p,'<f4').reshape(-1,2).astype(float)
def kw(x):
    from scipy.signal import lfilter
    b1=[1.53512485958697,-2.69169618940638,1.19839281085285];a1=[1,-1.69065929318241,0.73248077421585];b2=[1,-2,1];a2=[1,-1.99004745483398,0.99007225036621]
    return lfilter(b2,a2,lfilter(b1,a1,x,axis=0),axis=0)
def loud(x):
    y=kw(x)**2; c=np.cumsum(np.vstack([np.zeros((1,y.shape[1])),y]),0); w=int(.4*SR); n=len(x)
    if n<w: return -0.691+10*np.log10(y.sum()/w+1e-12)
    e=(c[w:]-c[:-w]).sum(1)/w; return -0.691+10*np.log10(e.max()+1e-12)
BANDS=[(20,60),(60,150),(150,400),(400,1000),(1000,3000),(3000,6000),(6000,16000)]
def bands(m):
    X=np.abs(np.fft.rfft(m,1<<18))**2; f=np.fft.rfftfreq(1<<18,1/SR); t=X[(f>20)&(f<16000)].sum()+1e-20
    return [10*np.log10(X[(f>=a)&(f<b)].sum()/t+1e-9) for a,b in BANDS]
def env(m,ms=5):
    w=int(ms*SR/1000); e=np.sqrt(np.convolve(m**2,np.ones(w)/w,'same')); return e
def fall(e,db):
    p=e.argmax(); th=e[p]*10**(-db/20); k=np.where(e[p:]>th)[0]; return (k[-1] if len(k) else 0)/SR*1000
def onset(m): k=np.where(np.abs(m)>np.abs(m).max()*.02)[0]; return k[0] if len(k) else 0
def tone(m):
    o=onset(m); s=m[o+int(.02*SR):o+int(.42*SR)]; s=s*np.hanning(len(s)); X=np.abs(np.fft.rfft(s,1<<17)); f=np.fft.rfftfreq(1<<17,1/SR)
    pk,_=find_peaks(X[:int(6000/(SR/(1<<17)))],distance=int(12/(SR/(1<<17)))); pk=pk[np.argsort(-X[pk])][:12]; return [(f[p],20*np.log10(X[p]/X[pk[0]])) for p in pk]
if __name__=='__main__':
    d=sys.argv[1]; rows=[l.rstrip('\n').split('\t') for l in open(d+'/index.tsv')]
    print('nr name                          LUFS  | sub  low  lomid mid  himid pres air  | f20  f40 low20 ms | top partials')
    for r in rows:
        i=int(r[0]); x=load(f'{d}/{i:02d}.f32'); m=x.mean(1)
        if np.abs(m).max()<1e-6: print(i,r[2],'silent'); continue
        b=bands(m); e=env(m); lo=sosfilt(butter(4,200,'low',fs=SR,output='sos'),m); el=env(lo,10); t=tone(m)[:6]
        print(f"{i:2d} {r[2][:28]:28s} {loud(x):6.1f} |"+''.join(f'{v:5.0f}' for v in b)+f' | {fall(e,20):4.0f} {fall(e,40):5.0f} {fall(el,20):5.0f} | '+' '.join(f'{f:.0f}({a:.0f})' for f,a in t))
