"""Original Airloom launch cue, 12 bars at 120 BPM, synthesized without samples."""
import wave
import numpy as np

sr = 48000
mix = np.zeros((24*sr, 2))
rng = np.random.default_rng(12)
tau = np.pi*2

def put(when, signal, pan=0):
    i = int(when*sr)
    a = signal[:len(mix)-i]
    mix[i:i+len(a)] += a[:,None]*np.sqrt([1-pan,1+pan])

def seconds(d):
    return np.arange(int(sr*d))/sr

def hz(note):
    return 440*2**((note-69)/12)

def bell(when, note, gain, pan=0):
    t = seconds(2.3)
    p = tau*t*hz(note)
    a = np.sin(p + 1.02*np.exp(-13*t)*np.sin(2.01*p))
    a += .28*np.sin(p*2.003)*np.exp(-4*t)+.13*np.sin(3.995*p)*np.exp(-6*t)
    a *= gain*np.exp(-3.75*t)*(1-np.exp(-230*t))
    put(when,a,pan)
    put(when+.375,a*.21,-pan*.7)
    put(when+.75,a*.095,pan)

def sweep(at):
    t=seconds(1)
    noise=np.convolve(rng.normal(0,1,len(t)),np.hanning(42)/9,mode='same')
    env=np.exp(-np.abs(t-.68)*np.where(t<.68,6,16))
    put(at-.68,noise*env*.09,.36)
    put(at-.67,noise[::-1]*env*.085,-.42)

chords=[
    (38, [54,57,61,64]), (33,[52,56,59,61]), (35,[54,57,61,62]), (31,[50,54,57,59]),
    (38,[54,57,61,64]), (40,[56,59,62,66]), (35,[54,57,61,62]), (31,[50,54,57,59]),
    (38,[54,57,61,64]), (33,[52,56,59,61]), (38,[54,57,61,64])]
for bar,(root,chord) in enumerate(chords):
    start=2*bar
    t=seconds(3.65)
    env=(1-np.exp(-9*t))*np.minimum(1,np.exp(-2.7*(t-1.28)))
    for j,n in enumerate(chord):
        phase=tau*t*hz(n)
        sound=np.sin(phase)+.53*np.sin(phase*1.004)+.19*np.sin(phase*2)
        put(start,sound*.037*env,(-1)**j*.56)
    for pos in ([0,.75,1.5] if bar in range(2,10) else [0]):
        t=seconds(1.8 if pos==0 else .47)
        p=tau*t*hz(root)
        b=np.sin(p)+.26*np.sin(p*2)+.15*np.sin(p*3)
        put(start+pos,b*.23*np.exp(-2.5*t)*(1-np.exp(-26*t))*np.minimum(1,(t[-1]-t)*20))
    if bar < 10:
        for k,j in enumerate([1,3,0,2,3,1,2,0]):
            if bar in (0,1,6) and k%2: continue
            bell(start+.25*k,chord[j]+12,.064 if k%2 else .09,(-1)**k*.48)
    if 2<=bar<10:
        for pos in ([0,1,1.75] if bar in (3,7) else [0,1]):
            t=seconds(.48)
            kick=np.sin(tau*(48*t+2.4*(1-np.exp(-37*t))))*np.exp(-11*t)
            put(start+pos,kick*.55)
        for pos in [.5,1.5]:
            t=seconds(.17)
            snap=rng.normal(0,1,len(t))*np.exp(-31*t)
            put(start+pos,(snap*.081+.09*np.sin(1100*t)*np.exp(-29*t)),.14)
        for pos in [.25,.75,1.25,1.75,1.875]:
            t=seconds(.105)
            hat=np.diff(rng.normal(0,1,len(t)+1))*np.exp(-55*t)
            put(start+pos,hat*.023,-.31 if pos<1 else .31)
for at in [4,8,12,16,20]:
    sweep(at)
for at,notes in [(.45,[76,81]),(4.14,[78,81,85]), (8.35,[81,85]),(12.28,[78,74]),
                 (17.98,[76,81]), (20.22,[69,76,81,85])]:
    for j,n in enumerate(notes):
        bell(at+j*.127,n,.14,-.22+j*.15)
# A short diffuse stereo tail keeps the percussion distinct.
dry=mix.copy()
for delay in np.linspace(.033,.52,25):
    i=int(sr*delay)
    mix[i:]+=dry[:-i,::-1]*rng.choice([-1,1])*.047*np.exp(-3*delay)
mix=np.tanh(mix*1.32)
mix*=.88/np.abs(mix).max()
mix[-sr:] *= np.linspace(1,0,sr)[:,None]
with wave.open('build/film/score.wav','w') as f:
    f.setparams((2,2,sr,0,'NONE',''))
    f.writeframes((mix*32767).astype('<i2').tobytes())
