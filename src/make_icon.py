"""Rasterise Drawdrey's slanted D and two-tone nib as a Windows icon."""
from math import hypot
import struct
from pathlib import Path

def pixel(x,y):
    if hypot(max(0,abs(x)-.56),max(0,abs(y)-.56))>.42:
        return None
    x,y=(x+.24*y)*1.31,y*1.31
    if -.72<=x<=-.34 and -.35<=y<.35-.76*(x+.72):
        return (126,214,197)
    if x>=-.72 and .49<=hypot(max(x,0),y)<=.84:
        return (240,241,243)
    return (26,27,30)
def icon(size):
    header = struct.pack("<IiiHH6I",40,size,size*2,1,32,0,size*size*4,0,0,0,0)
    data = bytearray()
    for y in reversed(range(size)):
        for x in range(size):
            samples = [c for i in range(4) for j in range(4) if (c:=pixel(((x+(i+.5)/4)/size-.5)*2.04,((y+(j+.5)/4)/size-.5)*2.04))]
            if not samples:
                data.extend(bytes(4))
            else:
                data.extend([sum(v)//len(samples) for v in zip(*samples)][::-1]+[round(len(samples)*255/16)])
    return header + data + bytes(((size+31)//32)*4*size)
sizes = [16,24,32,48,64,128,256]
head = struct.pack("<3H",0,1,len(sizes))
body = bytearray()
for s in sizes:
    block=icon(s)
    head+=struct.pack("<4B2H2I",s%256,s%256,0,0,1,32,len(block),6+16*len(sizes)+len(body))
    body.extend(block)
Path(__file__).with_name("drawdrey.ico").write_bytes(head+body)
