"""Свои значки в стиле Windows 95: 32x32, 16 цветов, без сглаживания. Нарисованы с нуля."""
from PIL import Image, ImageDraw
K, W, G, D = (0,0,0,255), (255,255,255,255), (192,192,192,255), (128,128,128,255)
Y, O, NAVY, BLUE = (255,255,0,255), (128,128,0,255), (0,0,128,255), (0,0,255,255)
TEAL, CYAN, RED, GREEN, MAROON = (0,128,128,255), (0,255,255,255), (255,0,0,255), (0,128,0,255), (128,0,0,255)
LIME = (0,255,0,255)

def new(): 
    im = Image.new('RGBA', (32, 32), (0,0,0,0)); return im, ImageDraw.Draw(im)

def folder():
    im, d = new()
    # язычок
    d.polygon([(2,7),(4,5),(11,5),(13,7),(13,9),(2,9)], fill=Y, outline=K)
    # тело
    d.rectangle([2,9,28,26], fill=Y, outline=K)
    d.line([(3,10),(27,10)], fill=W)          # блик сверху
    d.line([(3,10),(3,25)], fill=W)           # блик слева
    d.line([(27,11),(27,25)], fill=O)         # тень справа
    d.line([(4,25),(27,25)], fill=O)          # тень снизу
    d.line([(29,10),(29,27)], fill=K); d.line([(3,27),(29,27)], fill=K)  # падающая тень
    return im

def document():
    im, d = new()
    d.polygon([(7,3),(20,3),(25,8),(25,28),(7,28)], fill=W, outline=K)
    d.polygon([(20,3),(20,8),(25,8)], fill=G, outline=K)
    for y in range(11, 26, 3):
        d.line([(10, y), (22 if y < 23 else 17, y)], fill=D)
    d.line([(26,9),(26,29)], fill=D); d.line([(8,29),(26,29)], fill=D)
    return im

def globe():
    im, d = new()
    d.ellipse([3,3,28,28], fill=BLUE, outline=K)
    # материки — свои пятна
    d.polygon([(9,7),(14,6),(16,9),(13,12),(14,16),(10,18),(8,14),(6,11)], fill=GREEN)
    d.polygon([(18,14),(23,12),(26,16),(24,22),(19,24),(17,19)], fill=GREEN)
    d.polygon([(19,6),(22,7),(21,9),(18,8)], fill=GREEN)
    d.arc([3,3,28,28], 200, 290, fill=CYAN)   # блик
    d.ellipse([3,3,28,28], outline=K)
    return im

def joystick():
    im, d = new()
    d.polygon([(4,22),(8,18),(24,18),(28,22),(28,27),(4,27)], fill=D, outline=K)
    d.line([(5,22),(27,22)], fill=G)
    d.rectangle([15,8,17,19], fill=K)
    d.ellipse([11,2,21,11], fill=RED, outline=K)
    d.point((14,4), fill=W); d.point((15,4), fill=W); d.point((14,5), fill=W)
    d.rectangle([7,23,10,25], fill=RED, outline=K)
    d.rectangle([22,23,25,25], fill=MAROON, outline=K)
    return im

def program():
    """Окно программы: серый корпус, синий заголовок."""
    im, d = new()
    d.rectangle([2,4,29,27], fill=G, outline=K)
    d.rectangle([3,5,28,9], fill=NAVY)
    d.rectangle([25,6,27,8], fill=G)
    d.rectangle([4,11,27,26], fill=W, outline=D)
    d.line([(30,5),(30,28)], fill=K); d.line([(3,28),(30,28)], fill=K)
    return im

def overlay():
    """Стрелка ярлыка: белый квадратик с чёрной загнутой стрелкой (левый нижний угол)."""
    im, d = new()
    d.rectangle([0,21,10,31], fill=W, outline=K)
    d.line([(3,29),(3,26),(4,25),(7,25)], fill=K, width=1)
    d.line([(4,29),(4,27),(5,26),(7,26)], fill=K, width=1)
    d.polygon([(6,23),(9,25),(6,28)], fill=K)
    return im

icons = {'folder': folder(), 'document': document(), 'globe': globe(), 'joystick': joystick(),
         'program': program(), 'shortcut': overlay()}
for name, im in icons.items():
    im.save(f'c95_{name}.ico', format='ICO', sizes=[(32,32)])
sheet = Image.new('RGBA', (len(icons)*80+20, 120), (0,128,128,255))   # бирюзовый «стол» 95
for i, (name, im) in enumerate(icons.items()):
    sheet.paste(im.resize((64,64), Image.NEAREST), (20+i*80, 20), im.resize((64,64), Image.NEAREST))
sheet.save('sheet.png')
# как ярлык выглядит со стрелкой
combo = Image.alpha_composite(globe(), overlay())
combo.resize((128,128), Image.NEAREST).save('combo.png')
print('ok')
