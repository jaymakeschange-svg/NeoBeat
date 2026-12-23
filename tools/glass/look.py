# developing a render: linear light in, a picture out
import cv2, numpy as np, OpenEXR
def load(p):
    with OpenEXR.File(p) as f:
        c=f.channels()
        if 'RGB' in c: a=c['RGB'].pixels
        else: a=np.dstack([c[k].pixels for k in ('R','G','B')])
    return np.ascontiguousarray(a[...,:3][...,::-1]).astype(np.float32)     # B G R
def dev(a, ev=0.0, toe=.0):
    x=np.maximum(a,0)*(2.0**ev)
    # a soft shoulder, per channel but pulled towards the pixel's own brightness so bright things go white gently
    l=(x*np.array([.0722,.7152,.2126],np.float32)).sum(-1,keepdims=True)
    f=lambda v: np.where(v<.55, v, .55+.45*(1-np.exp(-(v-.55)/.45)))
    y=.65*f(x)+.35*x*(f(l)/np.maximum(l,1e-6)); y=np.clip(y,0,1)
    s=np.where(y<=.0031308,12.92*y,1.055*np.power(np.maximum(y,1e-8),1/2.4)-.055)
    return s
def save(p,s): cv2.imwrite(p,(np.clip(s,0,1)*255+.5).astype(np.uint8),[cv2.IMWRITE_JPEG_QUALITY,93])
