# make-para-sound.py <out.wav>: Strategy's para_open.wav, a parachute opening. Made from noise only: the pack's flap, the rush of air, the cloth's crack as it fills, a flutter dying out.
import sys,wave
import numpy as np
R=22050; n=int(R*1.25); t=np.arange(n)/R; g=np.random.default_rng(8192)
def band(lo,hi):
    f=np.fft.rfft(g.standard_normal(n)); q=np.fft.rfftfreq(n,1/R)
    f*=1/(1+(lo/np.maximum(q,1))**4)/(1+(q/hi)**4); x=np.fft.irfft(f,n); return x/np.abs(x).max()
def hump(at,rise,fall): return np.where(t<at,np.exp(-((t-at)/rise)**2),np.exp(-(t-at)/fall))
flap=band(700,4200)*hump(0.035,0.012,0.035)*0.45
rush=band(250,2600)*hump(0.30,0.13,0.10)*0.55
crack=band(90,1500)*hump(0.36,0.008,0.075)*1.0+np.sin(2*np.pi*(95-40*(t-0.36))*(t-0.36))*hump(0.36,0.006,0.07)*0.55
flut=band(180,1700)*hump(0.45,0.06,0.28)*(0.55+0.45*np.sin(2*np.pi*13*t+0.6*np.sin(2*np.pi*3*t)))*0.30
x=np.tanh((flap+rush+crack+flut)*1.3); x*=np.minimum(1,(1.25-t)/0.08); x*=0.89/np.abs(x).max()
w=wave.open(sys.argv[1],'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((x*32767).astype('<i2').tobytes()); w.close()
