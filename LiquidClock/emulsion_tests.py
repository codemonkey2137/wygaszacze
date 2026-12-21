"""Independent numerical tests of coalescence and wetting (no clock forcing)."""
import numpy as np, json
from pathlib import Path
from test_physics import advance
from reference import DT
from scipy.ndimage import label

def run():
 results={}
 for mode in ('film','coalesce'):
  n=64;y,x=np.mgrid[:n,:n];sig=lambda d:1/(1+np.exp(np.clip(d/.72,-40,40)))
  if mode=='film':
   r=np.hypot(x-32,y-32);a=sig(r-12);b=(1-a)*(.12+.84*sig(x-32));c=np.stack([a,b,1-a-b],-1).astype('f');edge=(r>11)&(r<14)&(x>35)
  else:
   a=np.maximum(sig(np.hypot(x-23,y-32)-10),sig(np.hypot(x-43,y-32)-10));c=np.stack([a,1-a,np.zeros_like(a)],-1).astype('f');edge=np.zeros_like(a,dtype=bool);edge[31:34,31:35]=True
  v=np.zeros((n,n,2),np.float32);p=np.zeros((n,n),np.float32);V=np.zeros_like(p);initial=c.sum((0,1),dtype=np.float64);samples=[]
  for k in range(801):
   if k%200==0:samples.append(dict(seconds=k*DT,oil_at_contact=float(c[:,:,1][edge].mean()),A_at_contact=float(c[:,:,0][edge].mean()),A_components=int(label(c[:,:,0]>.5)[1]),mass_error_absolute=float(np.max(np.abs(c.sum((0,1),dtype=np.float64)-initial)))))
   if k<800:c,v,p,res,cf=advance(c,v,p,V,0,k*DT,False)
  results[mode]=samples
 results['coalescence_pass']=results['coalesce'][0]['A_components']==2 and results['coalesce'][-1]['A_components']==1
 results['film_note']='Oil initially present as dilute component and reservoir; no claim of spontaneously enclosed shell.'
 Path('emulsion-test.json').write_text(json.dumps(results,indent=2));print(json.dumps(results,indent=2))
if __name__=='__main__':run()
