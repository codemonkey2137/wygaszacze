"""Linear diagnostic about measured homogeneous mean, not a nonlinear Hopf search."""
from pathlib import Path
import json
import numpy as np
p=Path(__file__).parent
r=json.loads((p/'measurements.json').read_text());m=np.array(r['mass_initial']);x,y,e=m/m.sum();K=.32;M=1.1;B=.30;a=r['a']
f2=lambda c:2*B*(1-6*c+6*c*c)
d1=f2(x)+f2(e);d2=f2(y)+f2(e);off=f2(e)
q=np.linspace(0,8,10001); threshold=np.sqrt(((d1-d2)/2)**2+(off+K*q)**2)
growth=[]
for Q in q:
    eig=np.linalg.eigvals(-M*Q*np.array([[d1+2*K*Q,off+K*Q+a],[off+K*Q-a,d2+2*K*Q]]));growth.append(max(eig.real))
result={'mean_phase':[float(x),float(y),float(e)],'a':a,'minimum_complex_eigenvalue_threshold':float(threshold.min()),'q_at_minimum':float(q[threshold.argmin()]),'trace_zero_q':float(-(d1+d2)/(4*K)),'hopf_for_nonnegative_q':False,'max_linear_growth_per_second':float(max(growth)),'note':'Complex eigenvalues are not a Hopf bifurcation. This homogeneous linearization has no trace-zero mode for q>=0. A nonlinear threshold in the forced heterogeneous lamp was not measured.'}
(p/'linear_stability.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
