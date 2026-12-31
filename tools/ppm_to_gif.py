import pathlib,sys
from PIL import Image,ImageChops
root=pathlib.Path(sys.argv[1]);dst=pathlib.Path(sys.argv[2])
files=sorted(root.glob('*.ppm'));assert len(files)==120
frames=[]
for file in files:
    with Image.open(file) as im:frames.append(im.convert('RGB').resize((384,216),Image.Resampling.BICUBIC))
assert any(ImageChops.difference(frames[0],im).getbbox() for im in frames[1:])
dst.parent.mkdir(parents=True,exist_ok=True)
frames[0].save(dst,save_all=True,append_images=frames[1:],duration=50,loop=0,optimize=True)
