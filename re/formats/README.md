# Data formats

One Markdown file per format (header layout with offsets, byte order, the
Chaos.exe functions that read it, how it was verified). No game data
samples beyond magic numbers. Inventory of the German retail install
(2026-10-29; counts from `game_files/`, sizes in bytes):

| Ext | Count | Sizes | Magic / kind | Where | Notes, status |
|---|---|---|---|---|---|
| `.spr` | 181 | 1,228–4,011,440 | `SPR\0`, LE 32-bit header (size, version 4, frame count, offsets) | Sprites/, Bitmaps/, Interface/ | sprite sheets; "Incorrect Sprite Version" check in the exe. Open |
| `.ani` | 136 | 96–188,556 | `ANI\0`, LE, embeds sprite names | Creatures/ | creature animations. Open |
| `.sft` | 6 | 33,880–154,788 | `SFT\0`, LE | Sprites/ | bitmap fonts (640 and 800 variants). Open |
| `.ttd` | 17 | 301,548–860,824 | `TTD\0`, LE | Realms/*/*/ (CD only) | terrain tiles; "Incorrect terrain type data version". Open |
| `.tag` | 85 | 10,164–29,016 | fixed 8-byte text records (`UA000S1\0`…) | Realms/ | terrain tags per tile. Open |
| `.map` | 683 | 5,688–76,752 | no magic, entropy 8.0 bit/byte | Realms/*/*/ | **compressed or encrypted**; "Invalid map version". Open, priority for Phase 5 |
| `.mps` | 683 | 16–3,176 | `MPS\0`, LE | Realms/ | map sections. Open |
| `.nod` | 683 | 2,988–101,294 | `NOD\0`, LE | Realms/ | path nodes (pathfinding). Open |
| `.evt` | 685 | 16–5,776 | `EVT\0`, LE | Realms/ | map events/triggers. Open |
| `.fp` | 41 | 708–7,772 | `.FP\0`, LE | Interface/RealmViewer/ | flag paths on the realm map. Open |
| `.wzd` | 101 | 236–14,202 | INI-style text (`; wizard specification…`) | Wizards/ | wizard definitions. Text, parse as INI |
| `.cfg` | 186 | — | INI text, Windows-1252 | CFG/, Interface/, Realms/ | read with `GetPrivateProfileStringA`; German strings |
| `CFG/Encrypted/*.cfg` | 11 | 1,417–7,770 | no magic, entropy ~7.9 | CFG/Encrypted/ | game tables (ai, chaos, creature, spells, …) **compressed + encrypted**; plain-text versions of the same files sit in CFG/. Which one the game reads: open (exe references `Cfg/Encrypted/*.cfg`) |
| `Nl.cfg` | 1 | 605 | every byte + 10 | root | profanity filter list |
| `.dat` | 2 | 508,440–761,004 | LE ints + IEEE floats, entropy 4.5 | AI/ | `Brain.dat`, `Experien.dat`: the learning AI's weights; float exactness matters |
| `.wbt` | 2 | 167–179 | WinBatch script text | AI/ | developer tools, not read by the game |
| `.cur` | 20 | 326–2,558 | Windows .CUR | Cursors/ | standard format |
| `.pcx` | 124 | — | ZSoft PCX | various | standard format |
| `.bmp` | 48 | — | Windows BMP | Bitmaps/ | standard format |
| `.jpg` | 752 | — | JPEG | Interface/ | via `jpeg.dll` `jpeg_read` (custom wrapper) |
| `.tga` | 1 | — | Truevision TGA | Bitmaps/ | standard format |
| `.wav` | 356 | — | RIFF WAVE, parsed with `mmio*` | Sounds/, SpeechBox/ | PCM; check bit depths/rates in Phase 3 |
| `.avi` | 5 | 5.3–37.8 MB | Indeo 4 (IV41) 640x360 + PCM 22 kHz | FMV/ (CD only) | see docs/plan.md "FMV" |
| Redbook | 12 | 41 min | CD tracks 2–13 | CD | `tools/extract_cd.py` → `Music/TrackNN.aiff` |
| Save games | — | — | — | Save/ | none yet; create in winref, then analyze (Phase 7) |

All binary formats with a magic so far are little-endian (`SPR\0` etc.
followed by LE 32-bit fields): every field is read with explicit swapping
on the Mac.
