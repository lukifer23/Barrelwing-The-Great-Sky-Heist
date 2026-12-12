"""Bake the one- or two-game home screen using the game's own assets."""
from pathlib import Path
from io import BytesIO
from functools import lru_cache
import os
import sys
import zlib
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont

assets = Path(__file__).resolve().parents[2] / 'public/assets'
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
art = Image.open(assets/'ui/app-icon.png').convert('RGB').resize((244,244), Image.Resampling.LANCZOS)
navy, deep, cream, gold, mint = '#0b1730', '#071125', '#fff4d7', '#ffca50', '#65e7ca'


@lru_cache(None)
def font(size, title):
    face = TTFont(assets / 'fonts' / ('PressStart2P.woff2' if title else 'Silkscreen.woff2'))
    face.flavor = None
    stream = BytesIO()
    face.save(stream)
    return ImageFont.truetype(BytesIO(stream.getvalue()), size)


second = os.environ.get("TEKKO_SECOND_TITLE", "SECOND CARTRIDGE")


def render(active):
    im = Image.new('RGB', (640,480), navy)
    d = ImageDraw.Draw(im)
    def box(rect, fill, stroke=None, width=2, r=12):
        d.rounded_rectangle(rect, radius=r, fill=fill, outline=stroke, width=width)
    def text(x,y,label,size=20,color=cream,anchor='lm',title=False):
        face=font(size,title)
        bounds=d.textbbox((x,y),label,font=face,anchor=anchor)
        if min(bounds)<0 or bounds[2]>640 or bounds[3]>480:
            raise ValueError(label)
        d.text((x,y),label,font=face,anchor=anchor,fill=color)
    # Handheld-safe margins and a single focus ring shared by all actions.
    native = active>=11
    if active in (23,24):
        text(26,30,'BARRELWING',21,gold,title=True)
        text(613,29,'THE GREAT SKY HEIST',17,mint,'rm')
        text(26,85,'CHOOSE A MODE',18,cream,title=True)
        for i,(name,detail,exit_hint) in enumerate((
            ('CAMPAIGN','Three deliveries  /  Three profiles','Start  >  Save and Exit'),
            ('SKY SPRINT','Arcade runs  /  Family Challenge','Start + Select to exit'),
        )):
            y=119+i*148
            selected=active==23+i
            box((22,y,617,y+130),'#1a3958' if selected else '#142d4b',gold if selected else '#305174',4)
            if selected:
                d.polygon([(43,y+26),(58,y+36),(43,y+46)],fill=gold)
            text(78,y+35,name,23,gold if selected else cream,title=True)
            text(78,y+72,detail,19,cream)
            text(78,y+102,exit_hint,16,mint)
        text(25,445,'UP / DOWN  MOVE',17,'#acc5e1')
        text(320,445,'A  PLAY',17,mint,'mm')
        text(614,445,'B  BACK',17,'#acc5e1','rm')
        return im
    paired = active>=17 if native else active>=5
    active -= (17 if paired else 11) if native else (5 if paired else 0)
    extra=active==5
    text(26,30,'GAMES',22,cream,title=True)
    d.line((162,30,420,30),fill='#304868',width=2)
    text(613,29,'TEKKO ONE' if native else 'GAME BOY ADVANCE',17,mint,'rm')
    if paired:
        box((22,58,617,223),'#142d4b',gold if active==0 else '#305174',4,16)
        icon=art.resize((140,140),Image.Resampling.LANCZOS)
        mask=Image.new('L',icon.size)
        ImageDraw.Draw(mask).rounded_rectangle((0,0,139,139),12,255)
        im.paste(icon,(36,71),mask)
        text(198,100,'BARRELWING',25,gold if active==0 else cream,title=True)
        text(198,141,'THE GREAT SKY HEIST',20)
        text(198,183,'CAMPAIGN + SKY SPRINT' if native else 'SKY SPRINT EDITION',18,mint)
        box((22,235,617,324),'#142d4b',gold if extra else '#305174',4,14)
        box((48,255,110,303),deep,mint,2,6)
        box((57,261,101,282),'#285474',mint,1,3)
        for x in range(60,102,8):
            d.line((x,291,x,297),fill=gold,width=3)
        size=22
        while size>12 and d.textlength(second,font=font(size,False))>470:
            size-=1
        text(133,279,second,size,gold if extra else cream)
    else:
        box((22,58,617,324),'#142d4b',gold if active==0 else '#305174',4,18)
        mask=Image.new('L',art.size)
        ImageDraw.Draw(mask).rounded_rectangle((0,0,243,243),12,255)
        im.paste(art,(361,69),mask)
        text(46,111,'BARRELWING',29,deep,title=True)
        text(46,107,'BARRELWING',29,gold,title=True)
        text(46,148,'THE GREAT SKY HEIST',21)
        text(46,191,'CAMPAIGN + SKY SPRINT' if native else 'SKY SPRINT EDITION',18,mint)
        box((46,236,321,291),gold if active==0 else '#253f60',r=10)
        c=navy if active==0 else cream
        d.polygon([(73,252),(73,275),(89,264)],fill=c)
        text(107,265,'MODES' if native else 'PLAY GAME',20,c,title=True)
    for i,label in enumerate(('Settings','Tools','Power')):
        x=22+i*202
        selected=active==i+1
        box((x,342,x+191,407),gold if selected else '#162a45',gold if selected else '#304868',2)
        color=navy if selected else cream
        # Sliders, tool grid, power glyph.
        ix=x+31
        if i==0:
            for j,t in enumerate((-4,6,-2)):
                y=365+j*10
                d.line((ix-11,y,ix+11,y),fill=color,width=2)
                d.ellipse((ix+t-3,y-3,ix+t+3,y+3),fill=color)
        elif i==1:
            for dx in (-11,2):
                for dy in (-11,2):
                    d.rectangle((ix+dx,375+dy,ix+dx+8,375+dy+8),outline=color,width=2)
        else:
            d.arc((ix-12,364,ix+12,388),-60,240,fill=color,width=3)
            d.line((ix,360,ix,375),fill=color,width=3)
        text(x+54,375,label,20,color)
    text(25,445,'D-PAD  MOVE',17,'#acc5e1')
    text(208,445,'A  SELECT',17,mint)
    text(614,445,'B  FIRST GAME' if native else 'START + SELECT  EXIT GAME',15,'#acc5e1','rm')
    if active==4:
        im=Image.blend(im,Image.new('RGB',im.size,deep),0.82)
        d=ImageDraw.Draw(im)
        box((70,142,570,333),navy,gold,3)
        text(320,201,'POWER OFF?',24,cream,'mm',True)
        text(320,265,'A  POWER OFF     B  CANCEL',20,gold,'mm')
    return im


with (out/'screens.h').open('w') as header:
    for i in range(25):
        screen=render(i)
        screen.save(out/f'home-{i}.png')
        rgb=screen.tobytes()
        data=zlib.compress(rgb,9)
        header.write(f'static const unsigned char screen{i}[] = {{\n')
        for j in range(0,len(data),32):
            header.write(','.join(map(str,data[j:j+32]))+',\n')
        header.write('};\n')
