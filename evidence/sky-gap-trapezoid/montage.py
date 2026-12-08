
from PIL import Image, ImageDraw
faces=['rt','lf','bk','ft','up','dn']
W,H=512,256
img=Image.new('RGB',(W*3,H*2+40),(20,20,20))
d=ImageDraw.Draw(img)
for i,f in enumerate(faces):
    im=Image.open('D:/tmp-r3-sky-gap/skytex/%s.png'%f).convert('RGB').resize((W,H),Image.NEAREST)
    x=(i%3)*W; y=(i//3)*(H+20)
    img.paste(im,(x,y+20))
    d.text((x+6,y+4),f,fill=(255,255,255))
img.save('D:/tmp-r3-sky-gap/faces_montage.png')
print('ok',img.size)
