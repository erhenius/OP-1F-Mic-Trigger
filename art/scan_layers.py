from PIL import Image, ImageDraw
import numpy as np
import math
import random

WIDTH, HEIGHT = 202, 123
Y, X = np.mgrid[:HEIGHT, :WIDTH]
CX, CY = 101, 61
R = np.abs(X-CX)/91 + np.abs(Y-CY)/43
aperture = R < .956

# Trace the ragged, asymmetric opening in the approved artwork.
edge_x = [4,48,59,76,90,102,108,116,124,134,147,160,197]
upper = np.interp(X,edge_x,[60,59,57,51,46,37,29,25,32,40,48,57,60])
lower = np.interp(X,edge_x,[61,62,64,70,76,82,92,86,80,74,68,63,61])
aperture = (Y >= upper) & (Y <= lower)

def socket(texture):
    # Separate the green emission from the actual painted wall. Keep its amber
    # edge lights, deep magenta gaps and narrow, uneven vertical silhouettes.
    original=texture.astype(float)
    rr,gg,bb=original.transpose(2,0,1)
    green_signal=np.clip(gg-.45*rr-.08*bb,0,255)
    stain=np.clip(green_signal/15,0,1)
    # Interior texture sampled from the same x position, so vertical shards
    # retain depth even where the original emitter was hot white.
    tone=(original[15,:,0]*.072 + original[105,:,0]*.045)[None,:]
    inner=np.stack(np.broadcast_arrays(22+tone,6+.12*tone,23+.32*tone),axis=-1)
    background=original*(1-stain[:,:,None])+inner*stain[:,:,None]
    return background, green_signal
def glass():
    # Fixed translucent shards and crack junctions cross the aperture itself.
    im = Image.new('RGBA',(WIDTH,HEIGHT))
    d = ImageDraw.Draw(im)
    d.polygon([(34,0),(76,39),(83,58),(112,81),(132,123),(0,123),(0,0)],fill=(144,56,110,12))
    d.polygon([(201,9),(156,35),(143,52),(126,62),(156,70),(201,63)],fill=(230,101,132,17))
    d.polygon([(0,90),(56,82),(83,58),(64,78),(42,92),(0,102)],fill=(236,148,185,18))
    cracks=[
        [(34,0),(50,16),(55,18),(76,39),(77,46),(83,58),(98,68),(102,75),(112,81),(118,97),(132,122)],
        [(0,91),(39,88),(56,82),(67,70),(83,58)],
        [(83,58),(64,54),(51,45)],[(76,39),(92,31),(104,14),(114,0)],
        [(201,9),(174,22),(168,29),(156,35),(143,52),(126,62),(116,64)],
        [(143,52),(154,62),(156,70),(180,79),(201,96)],
        [(156,70),(174,65),(189,66),(201,63)],[(112,81),(91,96),(82,116)]]
    for j,path in enumerate(cracks):
        d.line([(x+1,y+1) for x,y in path],fill=(13,4,19,55),width=1)
        d.line(path,fill=(229,123,155,57 if j in (0,4) else 33),width=1)
    a=np.asarray(im).astype(float)
    return a[:,:,:3], a[:,:,3:]/255

glass_rgb, glass_alpha = glass()
# A pause, a rapid ocular saccade, a small corrective movement, then a fixation.
# Each landing is followed by two or three small fixations with a pause between.
targets=[
    (0,-.08,0),(.68,-.08,0),(.81,-.77,1.1),(1.00,-.77,1.1),
    (1.08,-.685,-.9),(1.24,-.685,-.9),(1.32,-.735,.85),
    (1.55,-.735,.85),(1.63,-.69,.2),(1.82,-.69,.2),
    (1.99,.88,-1.2),(2.20,.88,-1.2),(2.29,.775,.9),
    (2.47,.775,.9),(2.55,.835,-.6),(2.80,.835,-.6),
    (2.89,.79,.15),(3.16,.79,.15),(3.30,.30,.6),
    (3.43,.30,.6),(3.50,.39,-.75),(3.61,.39,-.75),
    (3.69,.325,.85),(3.79,.325,.85),(3.86,.365,.05),(3.97,.365,.05),
    (4.13,-.08,0),(4.25,-.08,0),(4.33,-.175,.85),(4.45,-.175,.85),
    (4.53,-.115,-.9),(4.66,-.115,-.9),(4.74,-.08,0),(4.85,-.08,0)]
def gaze(t):
    t%=targets[-1][0]
    for (a,x,y),(b,xx,yy) in zip(targets,targets[1:]):
        if t<=b:
            u=(t-a)/(b-a)
            f=u*u*(3-2*u)
            return x+(xx-x)*f, y+(yy-y)*f

# Transparent foreground strips carry narrow samples of the original wall.
# They translate on Y only; the fixed socket silhouette stays in the rear.
rng=random.Random(501)
splinters=[]
for i in range(92):
    x=round((i+rng.random())*WIDTH/92)
    length=rng.randrange(9,43)
    tint=rng.choice([(246,31,76),(221,34,101),(252,75,60),(246,58,118),(255,117,43)])
    splinters.append((x,length,rng.choice([-1,1])*rng.uniform(5,24),
                      rng.uniform(0,160),rng.randrange(2,7),rng.choice([-2,-1,1,2]),tint))

def pane(t):
    film=Image.new('RGBA',(WIDTH,HEIGHT))
    d=ImageDraw.Draw(film)
    for i,(x,h,speed,offset,jog,side,tint) in enumerate(splinters):
        y=int((offset+t*speed)%(HEIGHT+h+12))-h
        # Fine bright edge, fractured joint and a translucent body.
        d.polygon([(x,y),(x+side,y+2),(x+side,y+h//2),
                   (x+side+jog,y+h//2+2),(x+side+jog,y+h),(x+jog,y+h-3),
                   (x+jog,y+h//2+5),(x,y+h//2+3)],fill=(*tint,27+i%37))
        d.line([(x,y),(x,y+h//2),(x+jog,y+h//2+2),(x+jog,y+h-2)],
               fill=(*tint,73+i%64))
        d.line((x,y+1,x,y+max(2,h//6)),fill=(*tint,146+i%52))
    return film

def render(t,power,bed,focus):
    background, signal = bed
    pos, vertical = gaze(t)
    px = (108+pos*(51*.85))*(1-focus)+108*focus
    py = 60.5+1.10*(1.65*math.sin(1.7*t)+vertical)*(1-focus)
    xx = X-px
    yy = Y-py
    # The emitter carries the original broken phosphor waveform with it.
    sx=np.clip(np.rint(119+xx*.90).astype(int),0,WIDTH-1)
    sy=np.clip(np.rint(60.5+yy*.92).astype(int),0,HEIGHT-1)
    envelope=np.exp(-(xx/53)**4)
    bars=signal[sy,sx]*envelope
    core=np.exp(-(xx/2.1)**2-(yy/4.2)**2)
    haze=np.exp(-(xx/17.0)**2-(yy/9.0)**2)
    ray=np.exp(-np.abs(xx)/51-(yy/.78)**2)
    glow=(bars[:,:,None]*np.array([.83,1.95,.095])+
          core[:,:,None]*np.array([162,126,77])+
          haze[:,:,None]*np.array([30,65,4])+
          ray[:,:,None]*np.array([60,128,9]))
    # Face forward: broaden the frontal reflection and lift only the emitter.
    frontal=np.exp(-(xx/8.4)**2-(yy/10.5)**2)
    glow=glow*(1+.52*focus)+focus*frontal[:,:,None]*np.array([135,195,82])
    scene=np.minimum(255,background+glow*aperture[:,:,None])
    scene=scene*(1-glass_alpha)+glass_rgb*glass_alpha
    surface=Image.fromarray(np.uint8(scene*power)).convert("RGBA")
    surface.alpha_composite(pane(t))
    return surface.convert("RGB")
