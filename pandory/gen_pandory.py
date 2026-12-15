#!/usr/bin/env python3
"""Generate src/mame/pandory.mak and src/mame/pandory.c for MAME 0.139 from a list of driver source files.

usage: gen_pandory.py <mame-root> <driverlist.txt>

driverlist.txt: one driver source file name per line (without .c), '#' starts a comment.
  pacman            -> src/mame/drivers/pacman.c, with the machine/video/audio objects mame.mak lists for it
  custom:mydriver   -> src/mame/drivers/mydriver.c that is not in mame.mak (objects: just the driver itself)

It also scans the chosen sources for MDRV_CPU_ADD / MDRV_SOUND_ADD and writes the CPUS / SOUNDS lines they need,
and builds the DRIVER() list from the GAME/GAMEL/... macros of the chosen files.
"""
import re, sys, os, json

root, listfile = sys.argv[1], sys.argv[2]
want = [l.split('#')[0].strip() for l in open(listfile)]
want = [w for w in want if w]

lines = open(f'{root}/src/mame/mame.mak').read().split('\n')
# logical lines (continuations joined) are only used for the "$(DRIVERS)/x.o: <layout deps>" rules
logical, cur = [], ''
for l in lines:
    if l.rstrip().endswith('\\'):
        cur += l.rstrip()[:-1] + ' '
    else:
        logical.append(cur + l); cur = ''

objre = re.compile(r'\$\((DRIVERS|MACHINE|VIDEO|AUDIO)\)/([\w\-\.]+)\.o')
entries = {}   # driver basename -> the physical mame.mak line that lists its objects
for L in lines:
    P = L.strip().rstrip('\\').strip()
    toks = objre.findall(P)
    if toks and toks[0][0] == 'DRIVERS' and P.startswith('$(DRIVERS)/') and ':' not in P.split('.o')[0]:
        entries.setdefault(toks[0][1], P)

for w in list(want):                      # custom drivers that are not in mame.mak
    if w.startswith('custom:'):
        n = w.split(':', 1)[1]
        entries[n] = f'$(DRIVERS)/{n}.o'
        want[want.index(w)] = n

extra_snd = [w.split(':',1)[1] for w in want if w.startswith('sound:')]
extra_cpu = [w.split(':',1)[1] for w in want if w.startswith('cpu:')]
want = [w for w in want if not (w.startswith('sound:') or w.startswith('cpu:'))]
extra_objs = [w.split(':',1)[1] for w in want if w.startswith('obj:')]   # obj:machine/neocrypt -> $(MACHINE)/neocrypt.o
want = [w for w in want if not w.startswith('obj:')]
missing = [w for w in want if w not in entries]
if missing:
    print("WARNING: not found in mame.mak:", missing, file=sys.stderr)
chosen = [w for w in want if w in entries]

objs, srcfiles = [], []
dmap = {'DRIVERS': 'drivers', 'MACHINE': 'machine', 'VIDEO': 'video', 'AUDIO': 'audio'}
for w in chosen:
    for d, o in objre.findall(entries[w]):
        t = f'$({d})/{o}.o'
        if t not in objs:
            objs.append(t); srcfiles.append(f'{root}/src/mame/{dmap[d]}/{o}.c')

dmap2 = {'machine': 'MACHINE', 'video': 'VIDEO', 'audio': 'AUDIO', 'drivers': 'DRIVERS'}
for e in extra_objs:
    if e.startswith('emu/sound/'):                       # engine object the reduced link order would otherwise skip
        o = e.split('/')[-1]; t = f'$(EMUOBJ)/sound/{o}.o'; sp = f'{root}/src/emu/sound/{o}.c'
    else:
        d, o = e.split('/'); t = f'$({dmap2[d]})/{o}.o'; sp = f'{root}/src/mame/{d}/{o}.c'
    if t not in objs:
        objs.append(t); srcfiles.append(sp)

# ---- game list from GAME* macros ----
games = []
gre = re.compile(r'^\s*(?:GAME|GAMEL|GAMEB|GAMEBL|GAMEC|GAMEG?)\s*\(\s*[\w\?\-\+]+\s*,\s*(\w+)\s*,', re.M)
for w in chosen:
    t = open(f'{root}/src/mame/drivers/{w}.c', errors='ignore').read()
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    t = re.sub(r'^\s*//.*$', '', t, flags=re.M)
    t = re.sub(r'^#if 0.*?^#endif', '', t, flags=re.S | re.M)
    for n in gre.findall(t):
        if n not in games:
            games.append(n)

# ---- needed CPU / sound cores ----
cpu_types, snd_types = set(), set()
for p in srcfiles:
    if not os.path.exists(p):
        continue
    t = open(p, errors='ignore').read()
    cpu_types.update(re.findall(r'MDRV_CPU_(?:ADD|REPLACE)\(\s*"[^"]*"\s*,\s*(\w+)', t))
    snd_types.update(re.findall(r'MDRV_SOUND_(?:ADD|REPLACE)\(\s*"[^"]*"\s*,\s*(\w+)', t))

def token_map(makfile, var, srcdir):
    txt = open(makfile).read()
    res = {}
    for m in re.finditer(r'ifneq \(\$\(filter ([\w ]+),\$\(' + var + r'\)\),\)\n(.*?)\nendif', txt, re.S):
        toks, body = m.group(1).split(), m.group(2)
        types = set()
        for o in re.findall(r'\$\((?:CPU|SOUND)OBJ\)/([\w/\-]+)\.o', body):
            f = f'{srcdir}/{o}.c'
            if os.path.exists(f):
                s = open(f, errors='ignore').read()
                types.update(re.findall(r'DEFINE_LEGACY_(?:CPU|SOUND)_DEVICE\(\s*(\w+)\s*,', s))
                types.update(re.findall(r'const device_type (\w+)\s*=', s))
        for tok in toks:
            res[tok] = types
    return res

cm = token_map(f'{root}/src/emu/cpu/cpu.mak', 'CPUS', f'{root}/src/emu/cpu')
sm = token_map(f'{root}/src/emu/sound/sound.mak', 'SOUNDS', f'{root}/src/emu/sound')
need_cpu = {tok for tok, ty in cm.items() if ty & cpu_types}
need_snd = {tok for tok, ty in sm.items() if ty & snd_types}
unm_c = cpu_types - set().union(*cm.values())
unm_s = snd_types - set().union(*sm.values())
for t in list(unm_c):
    hit = [k for k in cm if k == t or k.startswith(t)]
    if hit: need_cpu.update(hit); unm_c.discard(t)
for t in list(unm_s):
    hit = [k for k in sm if k == t or k.startswith(t)]
    if hit: need_snd.update(hit); unm_s.discard(t)

need_snd.update(extra_snd); need_cpu.update(extra_cpu)
print(f"driver files: {len(chosen)}  objects: {len(objs)}  games: {len(games)}", file=sys.stderr)
print("CPUS   needed:", sorted(need_cpu), "unmapped:", sorted(unm_c), file=sys.stderr)
print("SOUNDS needed:", sorted(need_snd), "unmapped:", sorted(unm_s), file=sys.stderr)

# ---- layout dependency rules for the chosen drivers ----
dep = []
for L in logical:
    m = re.match(r'\s*\$\(DRIVERS\)/(\w+)\.o:\s*(\S.*)', L)
    if m and m.group(1) in chosen:
        dep.append(L.strip())

# ---- pandory.mak ----
mak = '''###########################################################################
#
#   pandory.mak
#
#   Reduced MAME 0.139 build for the Pandory DX (generated by gen_pandory.py)
#   Use:  make SUBTARGET=pandory ...
#
###########################################################################

MAMESRC = $(SRC)/mame
MAMEOBJ = $(OBJ)/mame

AUDIO = $(MAMEOBJ)/audio
DRIVERS = $(MAMEOBJ)/drivers
LAYOUT = $(MAMEOBJ)/layout
MACHINE = $(MAMEOBJ)/machine
VIDEO = $(MAMEOBJ)/video

OBJDIRS += \\
	$(AUDIO) \\
	$(DRIVERS) \\
	$(LAYOUT) \\
	$(MACHINE) \\
	$(VIDEO) \\

#-------------------------------------------------
# CPU cores needed by the drivers in pandory.c
#-------------------------------------------------

''' + ''.join(f'CPUS += {c}\n' for c in sorted(need_cpu)) + '''
#-------------------------------------------------
# sound cores needed by the drivers in pandory.c
#-------------------------------------------------

''' + ''.join(f'SOUNDS += {c}\n' for c in sorted(need_snd)) + '''
#-------------------------------------------------
# driver files
#-------------------------------------------------

DRVLIBS = \\
	$(MAMEOBJ)/pandory.o \\
''' + ''.join(f'\t{o} \\\n' for o in objs) + '''

#-------------------------------------------------
# layout dependencies
#-------------------------------------------------

''' + ''.join(d + '\n' for d in dep)
open(f'{root}/src/mame/pandory.mak', 'w').write(mak)

# ---- pandory.c ----
c = '''/******************************************************************************

    pandory.c

    mamedriv.c substitute file for the reduced "pandory" build (generated by gen_pandory.py).

******************************************************************************/

#include "emu.h"

#ifndef DRIVER_RECURSIVE

#define DRIVER_RECURSIVE

/* step 1: declare all external references */
#define DRIVER(NAME) GAME_EXTERN(NAME);
#include "pandory.c"

/* step 2: define the drivers[] array */
#undef DRIVER
#define DRIVER(NAME) &GAME_NAME(NAME),
const game_driver * const drivers[] =
{
#include "pandory.c"
	0	/* end of array */
};

#else	/* DRIVER_RECURSIVE */

''' + ''.join(f'\tDRIVER( {g} )\n' for g in games) + '''
#endif	/* DRIVER_RECURSIVE */
'''
open(f'{root}/src/mame/pandory.c', 'w').write(c)
json.dump({'cpus': sorted(need_cpu), 'sounds': sorted(need_snd), 'files': chosen, 'games': len(games), 'objs': len(objs)},
          open(os.path.join(os.path.dirname(os.path.abspath(listfile)), 'last_gen.json'), 'w'))
