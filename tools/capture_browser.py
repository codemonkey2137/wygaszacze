import argparse, pathlib, time
from playwright.sync_api import sync_playwright
from PIL import Image, ImageChops
p=argparse.ArgumentParser()
p.add_argument('page');p.add_argument('selector');p.add_argument('output')
a=p.parse_args()
out=pathlib.Path(a.output);out.parent.mkdir(parents=True,exist_ok=True)
with sync_playwright() as pw:
    browser=pw.chromium.launch(headless=True,args=['--enable-webgl','--use-angle=swiftshader','--enable-unsafe-swiftshader','--disable-dev-shm-usage'])
    page=browser.new_page(viewport={'width':640,'height':480},device_scale_factor=1)
    errors=[]
    page.on('pageerror',lambda e: errors.append(str(e)))
    page.goto('http://127.0.0.1:8765/'+a.page,wait_until='load',timeout=120000)
    if a.selector=='#screen':
        page.evaluate("const q=document.getElementById('quality');q.value='low';q.dispatchEvent(new Event('change',{bubbles:true}))")
        page.evaluate("document.getElementById('hud').hidden=true;document.getElementById('hint').hidden=true")
        page.wait_for_timeout(12000)
        if page.locator('#fatal').is_visible(): raise RuntimeError(page.locator('#fatal').inner_text())
    else:
        page.wait_for_timeout(2000)
    canvas=page.locator(a.selector)
    frames=[]
    import io
    start=time.monotonic()
    for i in range(120):
        b=canvas.screenshot(timeout=120000,animations='allow')
        im=Image.open(io.BytesIO(b)).convert('RGB')
        im.thumbnail((640,480),Image.Resampling.LANCZOS)
        frames.append(im.copy())
        page.wait_for_timeout(max(1,int((start+(i+1)*.05-time.monotonic())*1000)))
    browser.close()
    if errors: raise RuntimeError(errors)
    if not any(ImageChops.difference(frames[0],x).getbbox() for x in frames[1:]):raise RuntimeError('No frame change')
    if max(frames[0].getextrema()[0])<8 and max(frames[-1].getextrema()[0])<8:raise RuntimeError('Black canvas')
    palette=Image.new('RGB',(480,480))
    for i,frame in enumerate(frames[::12]):
        tile=frame.copy();tile.thumbnail((160,120));palette.paste(tile,((i%3)*160,(i//3)*120))
    palette=palette.quantize(colors=112)
    frames=[im.resize((480,round(im.height*480/im.width)),Image.Resampling.LANCZOS).quantize(palette=palette,dither=Image.Dither.NONE) for im in frames]
    frames[0].save(out,save_all=True,append_images=frames[1:],duration=50,loop=0,optimize=True)
    print(out,out.stat().st_size,'bytes; capture wall seconds',time.monotonic()-start)
