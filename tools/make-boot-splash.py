#!/usr/bin/env python3
import struct, zlib, os, sys
w,h=800,600
pixels=[]
for y in range(h):
    t=y/(h-1)
    r=int(18*(1-t)+24*t)
    g=int(24*(1-t)+34*t)
    b=int(32*(1-t)+42*t)
    pixels.append([(r,g,b)]*w)

def rr(x0,y0,rw,rh,rad,color):
    for y in range(int(y0),int(y0+rh)):
        for x in range(int(x0),int(x0+rw)):
            if x<0 or x>=w or y<0 or y>=h: continue
            dx=max(rad-x+x0,0,max(x-(x0+rw-rad-1),0))
            dy=max(rad-y+y0,0,max(y-(y0+rh-rad-1),0))
            if dx*dx+dy*dy <= rad*rad:
                pixels[y][x]=color

def circ(cx,cy,r,color):
    for y in range(int(cy-r),int(cy+r+1)):
        for x in range(int(cx-r),int(cx+r+1)):
            if 0<=x<w and 0<=y<h and (x-cx)**2+(y-cy)**2 <= r*r:
                pixels[y][x]=color

# logo
lx,ly,sz=340,185,96
tth=14
c=(120,214,210)
rr(lx,ly,tth,sz,tth//2,c)
rr(lx,ly,int(sz*0.62),tth,tth//2,c)
rr(lx+int(sz*0.62)-tth,ly,tth,int(sz*0.45),tth//2,c)
rr(lx,ly+int(sz*0.38),int(sz*0.58),tth,tth//2,c)
circ(lx+int(sz*0.72),ly+int(sz*0.82),tth//2,(190,240,228))

# text as simple bitmap (5x7)
font={
'P':["11110","10001","10001","11110","10000","10000","10000"],
'O':["01110","10001","10001","10001","10001","10001","01110"],
'W':["10001","10001","10001","10101","10101","10101","01010"],
'S':["01111","10000","10000","01110","00001","00001","11110"],
'C':["01110","10001","10000","10000","10000","10001","01110"],
'R':["11110","10001","10001","11110","10100","10010","10001"],
'A':["01110","10001","10001","11111","10001","10001","10001"],
'T':["11111","00100","00100","00100","00100","00100","00100"],
'E':["11111","10000","10000","11110","10000","10000","11111"],
' ': ["00000","00000","00000","00000","00000","00000","00000"],
's':["00000","00000","01111","10000","01110","00001","11110"],
'y':["00000","00000","10001","10001","01111","00001","01110"],
't':["00100","01110","00100","00100","00100","00100","00011"],
'e':["00000","00000","01110","10001","11111","10000","01110"],
'm':["00000","00000","11010","10101","10101","10001","10001"],
'l':["01100","00100","00100","00100","00100","00100","01110"],
'i':["00100","00000","00100","00100","00100","00100","00100"],
'g':["00000","00000","01111","10001","01111","00001","01110"],
'r':["00000","00000","10110","11001","10000","10000","10000"],
'.':["00000","00000","00000","00000","00000","00110","00110"],
'p':["00000","00000","11110","10001","11110","10000","10000"],
'U':["10001","10001","10001","10001","10001","10001","01110"],
'n':["00000","00000","10110","11001","10001","10001","10001"],
'u':["00000","00000","10001","10001","10001","10001","01110"],
'c':["00000","00000","01110","10000","10000","10001","01110"],
'a':["00000","00000","01110","00001","01111","10001","01111"],
}

def draw_text(text,x,y,scale,color):
    cx=x
    for ch in text:
        g=font.get(ch,font.get(ch.upper(),font[' ']))
        for ry,row in enumerate(g):
            for rx,px in enumerate(row):
                if px=='1':
                    for dy in range(scale):
                        for dx in range(scale):
                            X,Y=cx+rx*scale+dx,y+ry*scale+dy
                            if 0<=X<w and 0<=Y<h: pixels[Y][X]=color
        cx+=(6*scale)

draw_text("POWSCRATE OS", 250, 350, 4, (232,238,242))
draw_text("Un systeme simple. leger. calme.", 205, 405, 2, (150,164,176))

def write_png(path,pixels,w,h):
    raw=b''
    for row in pixels:
        raw += b'\x00'
        for r,g,b in row:
            raw += bytes([max(0,min(255,r)),max(0,min(255,g)),max(0,min(255,b))])
    def chunk(t,data):
        c=struct.pack('>I',len(data))+t+data
        return c+struct.pack('>I',zlib.crc32(t+data)&0xffffffff)
    out=b'\x89PNG\r\n\x1a\n'
    out+=chunk(b'IHDR', struct.pack('>IIBBBBB',w,h,8,2,0,0,0))
    out+=chunk(b'IDAT', zlib.compress(raw,9))
    out+=chunk(b'IEND', b'')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path,'wb').write(out)

write_png(sys.argv[1],pixels,w,h)
print('ok')
