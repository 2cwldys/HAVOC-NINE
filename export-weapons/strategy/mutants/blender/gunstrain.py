"""The strains' pictures: only veins, wounds and lamps take the colour (gunbake.py's _m.png says where). python gunstrain.py <parts folder>"""
import sys, glob, numpy as np
from PIL import Image
HUE = {'toxic': (118, 255, 30), 'acid': (255, 206, 16), 'alpha': (255, 52, 14)}
for f in glob.glob(sys.argv[1] + '/*_m.png'):
    d = np.array(Image.open(f.replace('_m.png', '.png')).convert('RGB')).astype(float); K = np.array(Image.open(f).convert('RGB')) / 255.; l = (d @ [.299, .587, .114])[..., None] / 255; vein, sore, lamp = np.minimum(1, K[..., :1] * 1.2) * .74, K[..., 1:2] * .44, K[..., 2:3]
    for n, h in HUE.items(): h = np.array(h, float); x = d * (1 - vein) + h * (.16 + l * 1.5) * vein; x = x * (1 - sore) + h * (l * 1.5 + .03) * sore; x = x * (1 - lamp) + h * lamp; Image.fromarray(np.clip(x, 0, 255).astype('u1')).save(f.replace('_m.png', f'_{n}.png'))
