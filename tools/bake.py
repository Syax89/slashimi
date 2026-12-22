"""Generates resources/images, src/c/glyphs.h and the resource list in package.json.

Needs: pip install pillow numpy playwright && playwright install chromium
       npm install --no-save @fontsource/barlow-condensed   (from the project root)
Run:   python3 tools/bake.py
"""
import base64,io,json,os
from PIL import Image
import numpy as np
from playwright.sync_api import sync_playwright as P
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','')
os.makedirs(R+'resources/images',exist_ok=True)
eng=open(R+'tools/engine.js').read().replace("window.PebbleFaces = {","window.PebbleFaces = { digit, poly,")
font=base64.b64encode(open(R+'node_modules/@fontsource/barlow-condensed/files/barlow-condensed-latin-700-normal.woff2','rb').read()).decode()
j=json.load(open(R+'package.json'))
media=[]
mx=0
def save(name,url,text=False):
    global mx
    im=np.array(Image.open(io.BytesIO(base64.b64decode(url.split(',')[1]))).convert('RGBA')).astype(int)
    im=np.round(im/85)*85
    if text: im[...,:3]=255
    im[im[...,3]==0]=0
    mx=max(mx,len({tuple(p) for p in im.reshape(-1,4)}))
    Image.fromarray(im.astype('uint8'),'RGBA').save(f'{R}resources/images/{name}.png')
    media.append(dict(type='bitmap',name=name,file=f'images/{name}.png',memoryFormat='Smallest',spaceOptimization='memory'))
CH='0123456789%k.-'
with P() as p:
    b=p.chromium.launch(); g=b.new_page()
    g.set_content(f'<style>@font-face{{font-family:BC;font-weight:700;src:url(data:font/woff2;base64,{font})}}</style>')
    g.evaluate("document.fonts.load('700 20px BC')"); g.add_script_tag(content=eng)
    g.evaluate("""()=>{window.mk=(w,h,f)=>{const c=document.createElement('canvas');c.width=w;c.height=h;const x=c.getContext('2d');f(x);return c.toDataURL()}
    window.tx=(s,w,h,size)=>mk(w,h,c=>{c.translate(w/2,h/2);c.rotate(-.1);c.fillStyle='#fff';c.textAlign='center';c.textBaseline='middle';c.font='700 '+size+'px BC';c.fillText(s,0,0)})
    window.ms=(s,size)=>{const c=document.createElement('canvas').getContext('2d');c.font='700 '+size+'px BC';return c.measureText(s).width}}""")
    g.evaluate("()=>{window.dg=(n,min,h,w,H,lw)=>mk(w,H,c=>PebbleFaces.digit(c,n,w/2,H/2,h,{rot:-.1,skew:.1,fill:min?'#fff':'#000055',line:min?'#000055':'#fff',lw}))}")
    # H/M: hour and minute digits; HS/MS: the smaller set for Timeline Quick View
    for pre,h,w,H in (('',98,88,124),('S',72,68,94)):
        for m in (0,1):
            for n in range(10):
                save(('M' if m else 'H')+pre+str(n),g.evaluate(f"dg({n},{m},{h},{w},{H},{(5 if m else 4) if not pre else (4 if m else 3)})"))
    save('SLAB',g.evaluate("mk(52,64,c=>{c.translate(-152,-3);PebbleFaces.poly(c,[[153,12],[204,4],[204,58],[158,66]]);c.fillStyle='#000055';c.fill()})"))
    lab=[f'WEN{i}|{d}' for i,d in enumerate('SUN MON TUE WED THU FRI SAT'.split())]+[f'WIT{i}|{d}' for i,d in enumerate('DOM LUN MAR MER GIO VEN SAB'.split())]+['LBAT|BAT','LBPM|BPM','LSTEN|STEPS','LSTIT|PASSI']
    for l in lab:
        n,s=l.split('|'); save(n,g.evaluate(f"tx('{s}',52,28,{16 if len(s)>3 else 20})"),True)
    w={} # advance widths
    for pre,size in(('GA',30),('GB',22)):
        w[pre]=[]
        for i,c in enumerate(CH):
            save(f'{pre}{i:02}',g.evaluate(f"tx('{c}',28,36,{size})"),True); w[pre].append(round(g.evaluate(f"ms('{c}',{size})")*10))
    b.close()
assert mx<=16, 'too many colours for a palette bitmap'
open(R+'src/c/glyphs.h','w').write("// Generated: advance widths of the small slanted glyphs, in tenths of a pixel\n#pragma once\n#define GLYPHS \"%s\"\n#define GLYPH_COUNT %d\nstatic const uint16_t GLYPH_W[2][GLYPH_COUNT] = {{%s}, {%s}};\n"%(CH,len(CH),', '.join(map(str,w['GA'])),', '.join(map(str,w['GB']))))
q=j['pebble']; q['resources']['media']=media
json.dump(j,open(R+'package.json','w'),indent=2)
