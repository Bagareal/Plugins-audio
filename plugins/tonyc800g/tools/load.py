import numpy as np, scipy.signal as ss, glob
from scipy.io import wavfile
U='/mnt/user-data/uploads/'
F={('f','sony'):'8eb4ed02-Female_Vocal__Sony_C_800_G.wav',('f','u67'):'407224d4-Female_vocal__Vintage_neumann_U67.wav',('f','c12'):'5d6d5aa9-Female_Vocal__AKG_C12.wav',
   ('m','sony'):'f0881921-Male_vocl__Sony_C800G.wav',('m','u67'):'eed36410-Male_vocal__Vintage_Neumann_U67.wav',('m','c12'):'af0eae01-Male_vocal__AKG_C12.wav'}
def load(k):
    sr,x=wavfile.read(U+F[k])
    x=x.astype(np.float64)
    if x.dtype!=np.float64: pass
    return sr,x
if __name__=='__main__':
    for k in F:
        sr,x=load(k)
        mx=np.abs(x).max()
        scale = 2**31 if x.dtype==np.int32 else 1
        print(k,sr,x.shape, 'maxabs',mx, 'L==R', np.array_equal(x[:,0],x[:,1]), 'corr', np.corrcoef(x[:,0],x[:,1])[0,1])
