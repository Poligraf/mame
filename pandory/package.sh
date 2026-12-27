#!/bin/sh
# Build mame.zip (the Pandory layout) from a finished build.   Run from the MAME source root:  sh pandory/package.sh
#   BIN=./mame                  the cross-built executable (or ./mamepandory)
#   PRECOMP=<dir>               directory with libSDL-1.2.so.0 and libGL.so.1 from the toolchain repo's precompiles_sdl1_with_gl4es/
#   STRIP=/opt/pandorydx/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-strip
#   OUT=mame.zip
#   ALTBIN=<file>               optional second build, shipped as mame_arm for speed comparison
set -e
BIN=${BIN:-./mame}; PRECOMP=${PRECOMP:?set PRECOMP to precompiles_sdl1_with_gl4es}; OUT=${OUT:-$(pwd)/mame_crt.zip}
STRIP=${STRIP:-/opt/pandorydx/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-strip}
P=pandory/package; S=$(mktemp -d)
mkdir -p $S/mame_crt/pandory/mame_crt/libs $S/mame_crt/pandory/mame_crt/ctrlr $S/mame_crt/pandory/mame_crt/licenses $S/mame_crt/roms_pandory/scripts
cp $BIN $S/mame_crt/pandory/mame_crt/mame; $STRIP --strip-unneeded $S/mame_crt/pandory/mame_crt/mame
cp $PRECOMP/libSDL-1.2.so.0 $S/mame_crt/pandory/mame_crt/libs/
$STRIP --strip-unneeded -o $S/mame_crt/pandory/mame_crt/libs/libGL.so.1 $PRECOMP/libGL.so.1
cp $P/pandory.cfg $S/mame_crt/pandory/mame_crt/ctrlr/; cp $P/mame.ini $P/README.txt $P/games.txt $S/mame_crt/pandory/mame_crt/
cp docs/license.txt $S/mame_crt/pandory/mame_crt/LICENSE.txt; cp $P/licenses/* $S/mame_crt/pandory/mame_crt/licenses/
cp $P/mame_crt.sh $S/mame_crt/roms_pandory/scripts/
[ -n "$ALTBIN" ] && { cp "$ALTBIN" $S/mame_crt/pandory/mame_crt/mame_arm; $STRIP --strip-unneeded $S/mame_crt/pandory/mame_crt/mame_arm; chmod +x $S/mame_crt/pandory/mame_crt/mame_arm; }; chmod +x $S/mame_crt/pandory/mame_crt/mame $S/mame_crt/roms_pandory/scripts/*.sh
rm -f "$OUT"; (cd $S && zip -qr -X "$OUT" mame_crt); echo "wrote $OUT"; rm -rf $S
