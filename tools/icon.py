from PIL import Image,ImageDraw

icon=Image.new('RGBA',(1024,1024))
draw=ImageDraw.Draw(icon)
draw.rounded_rectangle((80,80,944,944),194,(11,18,22),outline=(45,59,66),width=6)
for shape in [[(9,0),(29,0),(25,6),(6,6)],[(5,9),(24,9),(19,15),(2,15)],[(1,18),(10,18),(-4,29)]]:
    draw.polygon([(270+18*left,261+18*top) for left,top in shape],(255,130,76))
icon.save('assets/Faultline.icns')
