"""Synthesize 'High Isles', an original 96 second seamless ambient loop for Skyward. No samples or outside recordings.
python-with-numpy Compose.py -- output.wav     Every note and the reverb wrap around the loop point, so the seam is exact."""
import sys, wave
import numpy as np
SR, LEN = 44100, 96
N = SR*LEN
g = np.random.default_rng(20261230)
mix = np.zeros((N,2)); wet = np.zeros((N,2))
hz = lambda m: 440*2**((m-69)/12)
def put(sig, t, gain, pan=0., send=.4):
    i = (int(t*SR)+np.arange(len(sig)))%N
    lr = np.array([np.cos((pan+1)*np.pi/4), np.sin((pan+1)*np.pi/4)])*gain
    s = sig[:,None]*lr
    np.add.at(mix,i,s*(1-send*.5)); np.add.at(wet,i,s*send)
def env(n,a,r):
    t = np.arange(n)/SR; d = n/SR
    return np.clip(t/a,0,1)**1.5*np.clip((d-t)/r,0,1)**1.5
def pad(m,d,bright=6):
    n = int(d*SR); t = np.arange(n)/SR; out = np.zeros(n); f = hz(m)
    for det in (-.0035,0,.0041):
        ph = g.uniform(0,6.28)
        for k in range(1,9):
            if f*k<9000: out += np.sin(2*np.pi*f*k*(1+det)*t+ph*k+.3*np.sin(2*np.pi*.13*t+k))*np.exp(-k/bright*2.2)/k**.6
    return out*env(n,3.6,4.2)*(1+.08*np.sin(2*np.pi*.21*t))/3
def pluck(m,d=4.5):
    n = int(d*SR); t = np.arange(n)/SR; f = hz(m)
    return sum(np.sin(2*np.pi*f*k*(1+.0004*k*k)*t)*np.exp(-t*(1.1+.9*k))*a for k,a in ((1,1),(2,.42),(3,.2),(4,.11),(6,.04)))*np.clip(t/.004,0,1)*np.clip((d-t)/.4,0,1)
def flute(m,d):
    n = int(d*SR); t = np.arange(n)/SR; f = hz(m); vib = .0045*np.sin(2*np.pi*4.7*t)*np.clip((t-.5)/1.1,0,1)
    ph = 2*np.pi*np.cumsum(f*(1+vib))/SR
    b = g.standard_normal(n); k = np.fft.rfftfreq(n,1/SR); b = np.fft.irfft(np.fft.rfft(b)*np.exp(-((k-f*2)/(f*.9))**2),n); b /= b.std()
    return (np.sin(ph)+.24*np.sin(2*ph)+.10*np.sin(3*ph)+.028*b)*env(n,.22,.55)
# D lydian colours, twelve seconds per chord.
chords = [(38,[57,62,66,69,76]),(47,[59,62,66,69,73]),(43,[59,62,66,69,71]),(45,[57,61,64,71,76]),(38,[57,62,66,73,76]),(40,[59,64,67,71,74]),(43,[59,62,66,69,74]),(45,[57,62,64,69,73])]
for c,(root,notes) in enumerate(chords):
    t0 = c*12
    put(pad(root,15,3),t0-.6,.115,0,.25); put(pad(root+12,15,4),t0-.6,.040,0,.3)
    for i,m in enumerate(notes): put(pad(m,15.5),t0-.8+.25*i,.040,(-.7+.35*i),.6)
    order = [0,2,4,3,1,2,4,2]
    for r in range(12):
        if (c*12+r)%7==5: continue
        m = notes[order[(r+c)%8]]+12*(1+(r%5==4))
        put(pluck(m),t0+r+(.02*g.standard_normal()),.050*(.65+.35*np.sin(r*1.3+c)),.55*np.sin(r*2.1+c),.75)
tune = [(6,78,2.6),(9,76,1.4),(10.5,74,3.4),(18,73,2.4),(20.6,74,1.2),(22,76,4.0),(31,74,2.2),(33.4,71,1.8),(35.4,69,3.6),(43,73,2.4),(45.6,76,3.2),
        (54,78,2.4),(56.6,81,1.8),(58.6,78,3.8),(67,79,2.4),(69.6,76,2.0),(71.8,74,3.4),(79,74,2.0),(81.2,76,1.6),(83,78,4.0),(90,76,2.2),(92.4,73,3.8)]
for t,m,d in tune: put(flute(m,d),t,.052,.12*np.sin(t),.8)
n = int(5.5*SR); t = np.arange(n)/SR; ir = np.zeros((N,2)); ir[:n] = g.standard_normal((n,2))*np.exp(-t*1.35)[:,None]*np.clip(t/.03,0,1)[:,None]
k = np.fft.rfftfreq(N,1/SR)
tone = 1/(1+(k/3600)**2)*(k/(k+140))
rev = np.stack([np.fft.irfft(np.fft.rfft(wet[:,i])*np.fft.rfft(ir[:,i])*tone,N) for i in (0,1)],1); rev *= .85*np.sqrt((wet**2).mean()/(rev**2).mean())
out = mix+rev
out = np.stack([np.fft.irfft(np.fft.rfft(out[:,i])*(k/(k+18)),N) for i in (0,1)],1)
out = np.tanh(out/np.abs(out).max()*1.15); out *= .70/np.abs(out).max()
step = np.abs(out[0]-out[-1]).max(); typical = np.quantile(np.abs(np.diff(out,axis=0)),.999)
with wave.open(sys.argv[-1],"wb") as f:
    f.setnchannels(2); f.setsampwidth(2); f.setframerate(SR); f.writeframes((out*32767).astype("<i2").tobytes())
rms = [20*np.log10(np.sqrt((out[i*SR*12:(i+1)*SR*12]**2).mean())) for i in range(8)]
print("SCORE seconds",LEN,"peak",round(float(np.abs(out).max()),3),"seam step",round(float(step),5),"p99.9 sample step",round(float(typical),5),"rms dB per 12 s",[round(float(x),1) for x in rms],"left/right balance dB",round(float(20*np.log10(out[:,0].std()/out[:,1].std())),2))
