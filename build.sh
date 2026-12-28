#!/bin/sh
# Build civ3-map-maker.exe with Python 3 and MinGW-w64. Needs no game files.
set -e
cd "$(dirname "$0")"; mkdir -p out
python3 - <<'PY'
import base64
core='\n'.join(open(f).read().replace("'use strict';",'') for f in('land.js','gen.js','facts.js','save.js'))
assert '</script' not in core
h=open('ui.html').read().replace('/*ICON*/','data:image/x-icon;base64,'+base64.b64encode(open('icon.ico','rb').read()).decode()).replace('/*CORE*/',"'use strict';"+core).encode()
open('out/app.html','wb').write(h)
open('out/page.h','w').write('static const unsigned char page[]={'+','.join(map(str,h))+'};\n')
PY
i686-w64-mingw32-windres icon.rc -o out/icon.o
i686-w64-mingw32-gcc -std=gnu11 -O2 -Wall -static -mwindows -s -Iout main.c out/icon.o -o out/civ3-map-maker.exe -lws2_32 -lshell32 -lole32 -luuid
