from PIL import Image, ImageDraw, ImageFilter
import math
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "logo.png"
S = 3
N = 512
W = H = N * S

def p(x, y):
    return (int(x*S), int(y*S))

def poly(draw, pts, fill, outline=None, width=1):
    draw.polygon([p(x,y) for x,y in pts], fill=fill)
    if outline:
        draw.line([p(x,y) for x,y in pts + [pts[0]]], fill=outline, width=max(1,int(width*S)), joint="curve")

# Deep navy radial field.
base = Image.new("RGB", (W, H), (5, 8, 22))
pix = base.load()
for y in range(H):
    for x in range(W):
        nx = (x/S - 256) / 360
        ny = (y/S - 248) / 360
        glow = max(0.0, 1.0 - math.sqrt(nx*nx + ny*ny))
        pix[x,y] = (int(5 + 7*glow), int(8 + 14*glow), int(22 + 30*glow))

# Subtle technical grid.
grid = Image.new("RGBA", (W,H), (0,0,0,0))
gd = ImageDraw.Draw(grid)
for i in range(32, 512, 32):
    gd.line([p(i,0),p(i,512)], fill=(46,88,126,22), width=1*S)
    gd.line([p(0,i),p(512,i)], fill=(46,88,126,22), width=1*S)
base = Image.alpha_composite(base.convert("RGBA"), grid)

# Neon shapes are painted separately to generate layered bloom.
shape = Image.new("RGBA", (W,H), (0,0,0,0))
d = ImageDraw.Draw(shape)
# Outer orbital ring with an intentional opening at the upper-right.
d.arc((p(62,62),p(450,450)), 205, 510, fill=(90,235,255,240), width=3*S)
d.arc((p(79,79),p(433,433)), 18, 170, fill=(161,90,255,210), width=2*S)
# Orbit tick marks.
for a in range(0,360,15):
    rad = math.radians(a)
    r1, r2 = (190,198) if a % 45 else (184,201)
    x1,y1 = 256+math.cos(rad)*r1, 256+math.sin(rad)*r1
    x2,y2 = 256+math.cos(rad)*r2, 256+math.sin(rad)*r2
    col = (70,225,255,135) if a % 30 else (183,114,255,180)
    d.line([p(x1,y1),p(x2,y2)], fill=col, width=2*S)

# Brain silhouette: linked lobes around a central neural stem.
brain_pts = [
 (188,145),(170,132),(151,135),(137,148),(133,168),(140,183),(130,199),
 (134,219),(149,230),(151,248),(168,260),(185,256),(199,270),
 (218,263),(231,272),(249,260),(264,267),(283,253),(300,258),
 (319,244),(318,225),(334,213),(332,193),(342,178),(335,159),
 (319,147),(301,146),(288,132),(269,137),(254,126),(235,137),
 (216,129),(201,141)
]
poly(d, brain_pts, (9,28,54,235), (106,238,255,255), 2.5)
# Lobe dividing seam.
d.line([p(228,139),p(220,159),p(228,177),p(218,196),p(228,216),p(220,238),p(228,262)], fill=(166,106,255,240), width=2*S)
# Neural paths.
paths = [
 [(158,165),(181,177),(180,202),(203,214),(202,241),(221,248)],
 [(169,221),(186,211),(194,190),(216,180),(218,157)],
 [(302,164),(282,175),(285,199),(262,211),(264,239),(246,252)],
 [(315,218),(296,208),(291,187),(270,180),(260,158)],
 [(184,151),(197,163),(194,179)],
 [(280,145),(269,159),(274,172)],
]
for path in paths:
    d.line([p(x,y) for x,y in path], fill=(81,231,255,230), width=2*S, joint="curve")
for x,y in [(158,165),(203,214),(221,248),(169,221),(216,180),(302,164),(262,211),(246,252),(315,218),(260,158),(184,151),(280,145)]:
    r=4*S
    d.ellipse((x*S-r,y*S-r,x*S+r,y*S+r), fill=(176,119,255,255), outline=(220,240,255,230), width=S)

# Cube core at the heart of the brain.
cube = [(235,185),(258,172),(281,185),(281,211),(258,225),(235,211)]
poly(d, cube, (8,20,43,255), (130,248,255,255), 2.5)
d.line([p(258,172),p(258,198),p(281,211)], fill=(145,109,255,255), width=2*S)
d.line([p(258,198),p(235,211)], fill=(78,226,255,255), width=2*S)
d.line([p(258,198),p(258,225)], fill=(78,226,255,255), width=2*S)

# Wave path cuts across the core and exits on either side.
wave = [(93,296),(125,296),(144,281),(161,309),(183,267),(207,296),(231,296),(246,283),(261,304),(281,267),(302,296),(331,296),(353,278),(376,278),(398,261),(417,261)]
d.line([p(x,y) for x,y in wave], fill=(96,243,255,255), width=4*S, joint="curve")
# small wave baseline and pulse ticks
for x in [94,116,138,160,182,204,226,248,270,292,314,336,358,380,402]:
    d.ellipse((x*S-2*S,294*S-2*S,x*S+2*S,294*S+2*S), fill=(173,112,255,210))

# ILL obstacle spikes below the orbit: unmistakable but not visually noisy.
spikes = [(130,343),(150,321),(169,343),(188,319),(207,343),(226,323),(245,343),(264,321),(283,343),(302,319),(321,343),(340,323),(359,343)]
d.line([p(117,345),p(373,345)], fill=(154,112,255,230), width=2*S)
for x,y in spikes:
    d.line([p(x-11,343),p(x,y),p(x+11,343)], fill=(173,111,255,245), width=2*S, joint="curve")

# Lower brand label plate.
d.rounded_rectangle((p(128,385),p(384,449)), radius=12*S, fill=(8,17,38,220), outline=(70,210,245,180), width=2*S)
# Custom compact lettering via DejaVu font if installed; fallback to default.
from PIL import ImageFont
font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
try:
    title_font = ImageFont.truetype(font_path, 27*S)
    sub_font = ImageFont.truetype(font_path, 9*S)
except OSError:
    title_font = ImageFont.load_default()
    sub_font = ImageFont.load_default()
text = "ILL AUTO"
bbox = d.textbbox((0,0), text, font=title_font, stroke_width=0)
tw = bbox[2]-bbox[0]
d.text(((W-tw)//2, 391*S), text, font=title_font, fill=(212,249,255,255), stroke_width=1*S, stroke_fill=(47,193,235,160))
sub = "COGNITIVE  /  2.2091"
sbox = d.textbbox((0,0), sub, font=sub_font)
sw = sbox[2]-sbox[0]
d.text(((W-sw)//2, 427*S), sub, font=sub_font, fill=(166,135,255,245))

# A few circuit traces at the corners.
for pts in [[(94,112),(112,112),(123,123)],[(399,113),(416,113),(427,124)],[(95,403),(108,403),(117,392)],[(396,402),(410,402),(421,391)]]:
    d.line([p(x,y) for x,y in pts], fill=(73,218,249,125), width=2*S)

# Composite crisp art with outer and inner bloom.
glow = shape.filter(ImageFilter.GaussianBlur(11*S))
soft = shape.filter(ImageFilter.GaussianBlur(4*S))
canvas = Image.alpha_composite(base, glow)
canvas = Image.alpha_composite(canvas, soft)
canvas = Image.alpha_composite(canvas, shape)
canvas = canvas.resize((N,N), Image.Resampling.LANCZOS)
canvas.save(OUT, "PNG", optimize=True)
print(f"wrote {OUT} ({canvas.size[0]}x{canvas.size[1]})")
