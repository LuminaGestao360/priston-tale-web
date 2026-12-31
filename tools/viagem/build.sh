#!/bin/bash
# build.sh <lower-case copy of the sources, already built once with web/bw.py --release> <emsdk folder> [output folder]
set -e
SRC=$1; source "$2/emsdk_env.sh" 2>/dev/null; HERE=$(cd "$(dirname "$0")"; pwd); OUT=${3:-/tmp/viagem}; mkdir -p "$OUT"
cd "$SRC"; OBJ=web/obj/release; F=$(cat web/emflags.txt)
grep -v 'include "field.h"\|include "caminho.h"' caminho.cpp > "$OUT/cam_inc.cpp"
I="-Iweb/ptwin/include -I. -Ismlib3d -Isinbaram -Ihobaram -Ihobaram/neweffect/hoeffect/script -I$OUT -idirafter thirdparty/mingw/include"
em++ -c -O2 -Wno-everything $F $I -include compat.h "${SIM:-$HERE/sim.cpp}" -o "$OUT/sim.o"
em++ -O1 $F "$OUT/sim.o" $(ls $OBJ/*.o | grep -v "/autohunt.cpp.o\|/caminho.cpp.o") -sMAX_WEBGL_VERSION=2 -sMIN_WEBGL_VERSION=2 -sFULL_ES3 -sASYNCIFY -sPTHREAD_POOL_SIZE=0 -sINITIAL_MEMORY=1024MB -sSTACK_SIZE=8MB -sENVIRONMENT=node,worker,web -sINVOKE_RUN=0 -sMODULARIZE -sEXPORT_NAME=Sim -lnodefs.js -sEXPORTED_RUNTIME_METHODS=addRunDependency,removeRunDependency,FS,NODEFS,ccall,HEAPU8,HEAP32 -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_PtNet_Receive -sFORCE_FILESYSTEM -sERROR_ON_UNDEFINED_SYMBOLS=0 -o "$OUT/sim.js"
