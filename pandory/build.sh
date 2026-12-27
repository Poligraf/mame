#!/bin/sh
# Cross-build MAME 0.139 for the Pandory DX.  Run from the MAME source root:   sh pandory/build.sh
#
# Build PC: x86_64 Linux with gcc, g++, make, python3 and libsdl1.2-dev (the dev package is only needed for four small
# host tools that the MAME build runs while building).
#
# Environment (all optional; the defaults match the Pandory SDK installed in /opt/pandorydx):
#   SDK=/opt/pandorydx
#   CROSS=$SDK/bin/arm-linux-gnueabihf                                prefix of the ARM compiler
#   SYSROOT=$SDK/arm-buildroot-linux-gnueabihf/sysroot                (omit if the compiler already knows its sysroot)
#   SDL_INC=$SYSROOT/usr/include        directory that contains SDL/SDL.h (sdl12-compat) and GL/gl.h (gl4es)
#   LIBDIR=$SYSROOT/usr/lib             directory with libSDL-1.2.so.0 (or libSDL.so) and libGL.so.1 (or libGL.so)
#   RTLINK=$LIBDIR                      directory with the runtime libraries libGL.so.1 needs (libgcc_s, librt, ...)
#   SUBTARGET=mame                      mame = every driver in 0.139 (about 8,800 games); pandory = 371 games, builds ~10x faster
#   OPTIMIZE=3  ARM_MODE=thumb   (thumb = Thumb-2 code, smaller; set ARM_MODE=arm for classic ARM code)
#   EXTRA_ARCH / EXTRA_LD   extra compiler / linker flags (used for the profile-guided build)
#   JOBS=number of CPU cores (nproc)
set -e
[ -f makefile ] && [ -d src/mame ] || { echo "run this from the MAME 0.139 source root: sh pandory/build.sh" >&2; exit 1; }
SDK=${SDK:-/opt/pandorydx}
# The Pandory toolchain checkout (Linaro GCC 6.3.1, the device's libraries, the SDL 1.2 + gl4es prebuilts)
LINARO=$SDK/existing_toolchain_gcc_6.3.1_linaro
SYSROOT=${SYSROOT-$LINARO/arm-linux-gnueabihf/libc}
[ -d "$SYSROOT" ] || SYSROOT=
CROSS=${CROSS:-$LINARO/bin/arm-linux-gnueabihf}
# SDL 1.2 and GL headers: sdl12-compat 1.2.64 and gl4es, made once in ports/.cache (see pandory/README-BUILD.txt)
SDL_INC=${SDL_INC:-$SDK/ports/.cache/sdl12-inc}
LIBDIR=${LIBDIR:-$SDK/precompiles_sdl1_with_gl4es}
RTLINK=${RTLINK:-$SDK/libraries_from_pandoradx}
SUBTARGET=${SUBTARGET:-mame}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 1)}
ROOT=$(pwd); B=$ROOT/pandory/.build
[ -f "$SDL_INC/SDL/SDL.h" ] || { echo "missing $SDL_INC/SDL/SDL.h (set SDL_INC)" >&2; exit 1; }
[ -f "$SDL_INC/GL/gl.h" ]  || { echo "missing $SDL_INC/GL/gl.h (set SDL_INC)" >&2; exit 1; }
mkdir -p $B/bin $B/lnk
# 1. -lSDL / -lGL resolve to sdl12-compat and gl4es; MAME runs `sdl-config`, so give it ours
for n in libSDL-1.2.so.0 libSDL.so;  do [ -e "$LIBDIR/$n" ] && ln -sf "$LIBDIR/$n" $B/lnk/libSDL.so && break; done
for n in libGL.so.1 libGL.so;        do [ -e "$LIBDIR/$n" ] && ln -sf "$LIBDIR/$n" $B/lnk/libGL.so  && break; done
[ -e $B/lnk/libSDL.so ] && [ -e $B/lnk/libGL.so ] || { echo "libSDL / libGL not found in $LIBDIR (set LIBDIR)" >&2; exit 1; }
cat > $B/bin/sdl-config <<SH
#!/bin/sh
for a in "\$@"; do case "\$a" in
  --cflags)  echo "-I$SDL_INC/SDL -I$SDL_INC -D_GNU_SOURCE=1 -D_REENTRANT" ;;
  --libs)    echo "-L$B/lnk -lSDL -lpthread" ;;
  --version) echo 1.2.64 ;;
esac; done
SH
chmod +x $B/bin/sdl-config
# 2. the reduced driver set is generated from pandory/drivers_v1.txt (the full set needs no generation)
if [ "$SUBTARGET" = pandory ]; then python3 pandory/gen_pandory.py "$ROOT" pandory/drivers_v1.txt; fi
# 3. host tools, built natively (they run on the build PC)
if [ "$SUBTARGET" = pandory ]; then NAME=mamepandory; else NAME=mame; fi
NV="TARGET=mame SUBTARGET=$SUBTARGET OSD=sdl TARGETOS=unix NOASM=1 PTR64=1 NO_X11=1 NO_OPENGL=1 NOWERROR=1"
TOOLS="file2str verinfo png2bdc m68kmake"; [ "$SUBTARGET" = mame ] && TOOLS="$TOOLS tmsmake"
make $NV maketree >/dev/null
NB=obj/sdl/${NAME}64/build; [ -x $NB/file2str ] || { T=; for t in $TOOLS; do T="$T $NB/$t"; done; make $NV -j"$JOBS" $T; }
# 4. cross compile.  Flags that matter with GCC 6:  -fno-delete-null-pointer-checks (MAME calls member functions on a null
#    'this' and tests it), -fsigned-char (MAME assumes x86's signed char), forced standard headers (old code relies on them).
make -f makefile TARGET=mame SUBTARGET=$SUBTARGET OSD=sdl TARGETOS=unix CROSS_BUILD=1 maketree >/dev/null
mkdir -p obj/sdl/$NAME/build; for t in $TOOLS; do cp -p $NB/$t obj/sdl/$NAME/build/; done
ISA=-mthumb; [ "$ARM_MODE" = arm ] && ISA=-marm
SR=; [ -n "$SYSROOT" ] && SR="--sysroot=$SYSROOT"
PATH=$B/bin:$PATH exec make -f makefile TARGET=mame SUBTARGET=$SUBTARGET OSD=sdl TARGETOS=unix CROSS_BUILD=1 \
  NOASM=1 NO_X11=1 NOWERROR=1 OPTIMIZE=${OPTIMIZE:-3} USE_DISPATCH_GL= \
  CC="@$CROSS-gcc" LD="@$CROSS-g++" AR="@$CROSS-ar" \
  ARCHOPTS="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $ISA $SR -fsigned-char -fno-tree-loop-vectorize -fno-tree-slp-vectorize -DPANDORY_NO_TYPE_SEARCH -DPANDORY_NO_DEBUGGER -fno-delete-null-pointer-checks -include stddef.h -include stdlib.h -include string.h $EXTRA_ARCH" \
  LDFLAGSEMULATOR="-Wl,-rpath-link,$RTLINK -Wl,--allow-shlib-undefined $EXTRA_LD" -j"$JOBS" "$@"
