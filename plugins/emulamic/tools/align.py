import numpy as np, scipy.signal as ss, warnings
warnings.filterwarnings('ignore')
from load import load, F
def mono(k):
    sr,x=load(k); return sr,x[:,0]/2**31
def align(ref,x,sr):
    # coarse: 11 kHz, band 150-3500
    b,a=ss.butter(4,[150/(sr/2),3500/(sr/2)],'band')
    d=4
    r=ss.decimate(ss.filtfilt(b,a,ref),d); y=ss.decimate(ss.filtfilt(b,a,x),d)
    c=ss.fftconvolve(r,y[::-1],'full'); lag=np.argmax(np.abs(c))-(len(y)-1)
    lag*=d
    # fine at full rate on a window
    best=None
    for L in range(lag-3*d,lag+3*d+1):
        a0=max(0,L); b0=max(0,-L); n=min(len(ref)-a0,len(x)-b0)
        seg=slice(0,n)
        cc=np.dot(ref[a0:a0+n],x[b0:b0+n])/np.sqrt(np.dot(ref[a0:a0+n],ref[a0:a0+n])*np.dot(x[b0:b0+n],x[b0:b0+n]))
        if best is None or abs(cc)>abs(best[1]): best=(L,cc)
    return best
if __name__=='__main__':
    for v in 'fm':
        sr,s=mono((v,'sony'))
        for m in ('u67','c12'):
            _,x=mono((v,m))
            L,cc=align(s,x,sr)
            print(v,m,'lag samples',L,'(%.3f s)'%(L/sr),'corr %.3f'%cc)
