import numpy as np, scipy.signal as ss, warnings, json
warnings.filterwarnings('ignore')
from align import mono
N=16384
def ltas(x,sr,gate_db=-45):
    f,t,Z=ss.stft(x,sr,window='hann',nperseg=N,noverlap=N//2,boundary=None)
    P=np.abs(Z)**2
    e=P[(f>150)&(f<5000)].sum(0)
    keep=e>e.max()*10**(gate_db/10)
    return f,P[:,keep].mean(1),keep.mean(),P[:,~keep].mean(1) if (~keep).any() else None
centres=np.array([31.5,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000])
def thirds(f,p):
    out=[]
    for c in centres:
        lo,hi=c/2**(1/6),c*2**(1/6); m=(f>=lo)&(f<hi)
        out.append(10*np.log10(p[m].mean()+1e-30))
    return np.array(out)
if __name__=='__main__':
    R={}
    for v in 'fm':
        for m in ('sony','u67','c12'):
            sr,x=mono((v,m)); f,p,frac,pn=ltas(x,sr)
            T=thirds(f,p)
            ref=T[(centres>=400)&(centres<=2500)].mean()
            R[(v,m)]=T-ref
            print(v,m,'active frames %.0f%%'%(100*frac))
    np.save('R.npy',{f'{a}_{b}':v for (a,b),v in R.items()},allow_pickle=True)
    print('%7s'%'Hz', *['%9s'%(v+'_'+m) for v in 'fm' for m in ('sony','u67','c12')])
    for i,c in enumerate(centres):
        print('%7.1f'%c,*['%9.1f'%R[(v,m)][i] for v in 'fm' for m in ('sony','u67','c12')])
    print('\nSony minus average of U67 and C12 (dB), female / male / mean')
    D={}
    for v in 'fm':
        D[v]=R[(v,'sony')]-0.5*(R[(v,'u67')]+R[(v,'c12')])
    for i,c in enumerate(centres):
        print('%7.1f  %6.1f %6.1f  %6.1f'%(c,D['f'][i],D['m'][i],(D['f'][i]+D['m'][i])/2))
