"""Extract the original paths and use the original physics with a vector drawing sink."""
from pathlib import Path
from math import pi,sin
import json,sys
from sea.letters import abc
Path('build').mkdir(exist_ok=True)
src=Path('sea/aquarium.c').read_text(encoding='utf-8')
src=src[src.index('typedef unsigned int U;'):src.index('void display(')]
src=src.replace('static P *canvas;', '')
a=src.index('static void type(')
b=src.index('static void label(')
src=src[:a]+'''static void type(int x,int y,int ch,int size,U c) {
    if(!c || x < -Q(15) || x>Q(span+14) || y< -Q(15) || y>Q(231)) return;
    glyph(x/256., y/256., ch,size,c);
}
'''+src[b:]
src='static const short wave[] = {'+','.join(str(round(256*sin(i*pi/512))) for i in range(1024))+'};\n'+src
Path('build/simulation.inc').write_text(src,encoding='utf-8')
paths=[]
for c,strokes in abc.items():
    for line in strokes:
        pts=', '.join('{%.5f,%.5f}'%(x,y) for x,y in line)
        paths.append(f'{{{ord(c)}, (const StrokePoint[]){{{pts}}}, {len(line)}}},')
Path('build/shapes.inc').write_text('\n'.join(paths))
# A checkout builds independently of the optional, untracked device snapshot.
snapshot = Path('sea/crab-growth.json')
g = {'meals': 0, 'skill': 0}
if '--share' not in sys.argv and snapshot.is_file():
    g = json.loads(snapshot.read_text())
assert 0<=g['meals']<1<<24 and 0<=g['skill']<=10
Path('build/growth.h').write_text('#define ORIGINAL_GROWTH %du\n'%(g['meals']+g['skill']*(1<<24)))
