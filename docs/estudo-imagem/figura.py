from pathlib import Path
import base64,zlib,struct
from xml.sax.saxutils import escape
W,H=1920,1080
def img(p,x,y):
    with open(p,'rb') as f:
        f.seek(27*W*H*3//2); a=f.read(W*H)
    w,h=50,26
    def chunk(tag,data):
        z=tag+data
        return struct.pack('>I',len(data))+z+struct.pack('>I',zlib.crc32(z))
    raw=b''.join(b'\0'+a[(y+i)*W+x:(y+i)*W+x+w] for i in range(h))
    return base64.b64encode(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b'')).decode()
def label(x,y,s,size):
    return f'<text x="{x}" y="{y}" font-size="{size}" font-family="sans-serif" fill="#242725">{escape(s)}</text>'
svg=['<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="810" height="440" viewBox="0 0 810 440"><rect width="810" height="440" fill="#faf9f4"/>',label(12,32,'Folha em queda e textura em movimento',24),label(12,59,'Mesmo instante, recortes de 50 × 26 pixels ampliados 5× sem suavização.',16)]
for i,(file,title) in enumerate([('clean.yuv','1. Referência limpa'),('src.yuv','2. Rastro antes do HEVC'),('rec.yuv','3. Após HEVC (alvo 100 Mbps)')]):
    x=12+i*266;svg.append(label(x,91,title,15))
    for y,sx,sy in [(105,444,202),(275,444,552)]:
        uri=img(file,sx,sy);svg.append(f'<image x="{x}" y="{y}" width="250" height="130" style="image-rendering:pixelated" xlink:href="data:image/png;base64,{uri}"/>')
svg.append(label(12,260,'Textura fina na mesma sequência',16))
svg.append(label(12,430,'Ensaio sintético, x265 por software. Não é uma captura do PS5.',14))
Path('comparacao.svg').write_text(''.join(svg)+'</svg>')
