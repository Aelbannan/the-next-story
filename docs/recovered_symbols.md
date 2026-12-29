# Recovered naming evidence

How the original source structure was investigated, and what we recovered.

## Bottom line

The disc has **no map file** — the gold standard for TU recovery (it would list every
object file, all symbols, and link order). The disc FST was fully enumerated: the data
partition contains game-data archives (`.pk`/`.pkh`/`.pfs`), shaders, `.brstm` audio,
`.thp` video, and exactly one code artifact besides the DOL: `LastWorld_tools.rso`.
No `.map`, `.elf`, `.rel`, or DWARF survives. The DOL itself carries no symbol metadata
(no `.comment`, no embedded name/hash tables — checked ASCII, UTF-16, and hash variants).

**What we have instead is a naming dictionary**: the RSO's symbol tables
(948 imports + 11,821 exports) give us the game's real function and class names.
See `lastworld_tools_symbols.txt`.

## Evidence inventory

### 1. Engine structure (from the symbol tables of the RSO)

The imports are the names that the module takes from the game; the exports are its own code, which
includes copies of the engine's inline functions and templates. 847 of the 948 imports are names in
`symbols.txt` now. The game does not have the others under that name: the linker removed them, the
compiler inlined them, or nobody has identified them yet.

The engine namespace is **`atn`** (Mistwalker's ATN engine). Major subsystems
(classes are CodeWarrior-mangled, e.g. `__ct__Q23atn4TaskFPQ23atn4Task`):

- `atn::Task`, `TaskBase` — task system
- `atn::Scene`, `Camera`, `Light`, `Model`, `ModelBase`, `ModelInstance` — rendering
- `atn::GraphicsDevice`, `RenderManager`, `Texture`, `DrawHelper`, `VideoTHP` (THP playback)
- `atn::SoundManager`, `SoundHandle`, `SoundCore`, `AudioDevice`, `SEF` — audio
- `atn::Loader`, `LoadHandle`, `FileList`, `LH_Binary`, `XmlDomReader`, `XmlElement`, `CsvBase` — IO/data
- `atn::NandManager`, `MemoryManager`, `DLAllocator` — NAND saves / memory
- `atn::Pad`, `CubePad`, `Keyboard` — input
- `atn::Mindows`, `MindowsFolder` — debug menu system
- `atn::d2a` (VarManager, KeyList), `D2A_Task`, `D2A_Layout` — 2D layouts and their variables
- `atn::EffectManager`, `EffFile`, `EfpFile`, `ColliObject`, `ColliTree` — effects/collision
- `db` (mangled `2db`) — data/database namespace: `GetCharaParam__2dbFPCc`, `GetEquipParam__2dbFii`, ...

Game code: `GameTask`, `BattleTask`, `CharaTask`, `CharaStatus`, `PlayerManager`,
`EnemyManager`, `Inventory`, `GameSaveData`, `GameLoadTask`, `GameSaveLoadCommon`,
`Sequence`, `Event::Manager/Sequence/Actor/Table`, `MapTask`, `MapManager`,
`GimmickManager`, `TownTask`, `GameCamera`, `GameUI`, `GameBgm`, `GameVoice`,
`NpcManager`, `ColliAttrManager`, `ChaseManager`, `Config`, `db::wp` (special effects of the equipment), ...

SDK: `GX*`, `AX*`, `WPAD*`, `ARC*`, `MEM*`, `OS*`, `SC*`, `TPL*`, `PSMTX*`, `PSVEC*`, `nw4r` (lyt/snd/homebutton).

### 2. Source file names embedded in the DOL (assert/panic strings)

```
atn_graphics_device.cpp   atn_nand.cpp        atn_video_thp.cpp    <- atn engine
snd_DvdSoundArchive.cpp   snd_SoundArchive.cpp  snd_SoundArchivePlayer.cpp
OSExec.c  OSPlayTime.c  OSReset.c  OSStateTM.c  dvdfs.c  vi3in1.c   <- Nintendo RVL SDK
d_nhttp.c  NHTTP_bgnend.c  NHTTP_os_RVL.c  dwc_auth_interface.c  dwc_lanmatch.c  ncdsystem.c
```

The strings of `TPL.c`, `arc.c`, `dvd.c` and `WUD.c` are there too, and six headers of nw4r.

The tools RSO additionally leaks `motcmd_view.cpp` (anonymous-namespace symbol).

### 3. RTTI strings in the DOL

`atn::Task`, `atn::TaskBase`, `atn::Model`, `Event::Puppeteer<atn::Model>`,
`Event::Puppeteer<CharaTask>`, `Event::Actor`, `Event::CommonData`,
`boost::bad_function_call` (engine uses Boost), `AI::Script::*` names.

### 4. Build metadata

- `revision.txt`: `29800` (SVN revision)
- `config.ini`: `BuildVersion 2365`, `BootSequence DebugMenu`, `DebugMenuType Default`
- `LastWorld.sel` references `LastWorld.elf` — DOL was linked from a full ELF (not on disc)
- RSO module path: `c:\programs\lw\trunk\lastworld\_bin\LastWorld_tools - Release\LastWorld_tools.plf`

So the disc still holds files of the developers' build. The DOL itself is a release build: the asserts
of the engine are compiled out, only those of nw4r and the SDK are left. MetroTRK in the DOL is a normal
part of the SDK and says nothing about debug menus.

## How to use this during decomp

1. `splits.txt` names a file for all of the code. The names of the files come from the
   class names, the evidence above and the link order; where a name is only a description,
   a comment at the top of the file says so. The two files in `src/unk/` have no name.
2. When a `fn_*` function is identified (by behavior, or by matching an imported
   symbol's signature), rename it in `symbols.txt`, in its header and in all sources
   that use it.
3. The lists in `lastworld_tools_symbols.txt` are the best source of real names. A name
   that is proven there is marked so in the source ("the name is in LastWorld_tools.rso");
   every other name is a description.
