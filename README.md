# jzintv

The source of **jzIntv**, Joe Zbiciak's Intellivision emulator and SDK-1600
tools, as a public GPL-2 repository. It exists to back a browser build of
the emulator. That build will be served to players, and the GPL requires its
source to be available. Upstream's own README is `README.txt`, and the
licence is `COPYING.txt`.

This is not upstream and is not affiliated with Joe Zbiciak. The source of
truth is his site: <http://spatula-city.org/~im14u2c/intv/>. The
`lutris/jzintv` repository on GitHub is a 2014 snapshot.

## What this repository holds

The first commit is upstream's `jzintv-20200712-src.zip`, unmodified apart
from the files listed below:

- URL: `http://spatula-city.org/~im14u2c/intv/dl/jzintv-20200712-src.zip`
- SHA-256: `b36b3b274d0fc05cb227818d4957f96620d23d8d6b7596c24f07675ced7129f3`

`.gitattributes` turns off line-ending conversion, so every committed file is
byte-for-byte what the archive holds. 726 of the files use CRLF line endings.
To check the import, unzip the archive and diff it against the first commit.
The only differences should be the 17 files below, plus this README and
`.gitattributes`.

Changes to the emulator come in later commits, each with its own message.

## What was left out, and why

Seventeen files in the archive are not here. Every one is a prebuilt binary,
or embeds one, that this repository has no way to rebuild or vouch for. A
public repository publishes whatever it holds, permanently, so it carries
only what it can account for.

| File | SHA-256 | Why |
|---|---|---|
| `bin/SDL.dll` | `c6d38fb535c7104e3898cc2e88ad43f524017797a64664e111fdc460102a8cb5` | Prebuilt Windows library; SDL's own licence, not GPL |
| `bin/SDL2.dll` | `435b076407a5154bd0592e08d741e51baf9f60cffd56c6eac4efac505c7825f7` | Same |
| `bin/libwinpthread-1.dll` | `3c12213f5d4640b0c8657326355676498e828246c56e585ae83d27fef5336bd8` | Prebuilt Windows library |
| `examples/spacepat/exe/fixsum.exe` | `a89e6bdff924e568709e62baf5b0bef05614c53a7e810e39b7479d8ad13ac72f` | Prebuilt Windows tool |
| `examples/spacepat/exe/makecity.exe` | `a034f38fd44ea5928105849568daa9b86c907eba752e6b8c60483fa29ab9a7a8` | Same |
| `examples/spacepat/exe/makerock.exe` | `e19f855fb63f22258a16f2a6c1c1736025ed5bbae5d24fca036d5bae7de84c55` | Same |
| `examples/spacepat/exe/maketmnt.exe` | `867ad51942407fba123040b8ef014b05d30a24a9e22414fd9888611af289c918` | Same |
| `examples/spacepat/exe/mkfont16.exe` | `81b55f48981d679751894548087986dcd13912b2e8dd1a3ef43783b8919d6ff5` | Same |
| `examples/spacepat/exe/pm16.exe` | `5381ff367842b9fa5a43150add7094bef56aa290d94c53982edcfd38a3b099bf` | Same |
| `examples/spacepat/exe/profile.exe` | `5e4ab1465fd77518c14aa624d045bf35d0393fb6c8213fd794a379229c355e61` | Same |
| `examples/spacepat/exe/sctc.exe` | `8980cdee2a1592d7f7f28bd080bf8f41dd729a5fac9fa9bac86d96ab9ca4ff98` | Same |
| `examples/spacepat/exe/today.exe` | `19aa23b623b29eb5e40af289e4d286937a2786fe085c0e973321ece15a4bc384` | Same |
| `examples/spacepat/exe/wasm3.exe` | `c55d661c449880cac8345c2013709753ff85a9b552cacdf9588ce17732b69760` | Same |
| `src/emscripten/miniexec.bin` | `942724997e6123e28cd52fdb8a7789451977c58de6046a1b342774beffe1c0b4` | EXEC-sized image with no stated licence or provenance |
| `src/emscripten/minigrom.bin` | `142388e519b116ed797a1c53ae3277f8c9bcce7fcc44db819dc10fe15cd28cee` | GROM-sized font image with no stated licence or provenance |
| `src/emscripten/fake_ecs.bin` | `1df8949b2e345ab8c00cb81fb6b83686e20a4080f969e5cd8b8d520a07cdaba2` | ECS-sized image with no stated licence or provenance |
| `src/emscripten/web_files.c` | `ef6a79142fe654cdbb611dabaa2563d965813a2b4e12bc7f3c3ab5bae3efd052` | Embeds the three images above, compressed, as C arrays |

The three images are upstream's stand-ins for the console's BIOS, used to
boot its web demo. Their CRC-32s are not those of Mattel's EXEC (CBCE86F7) or
GROM (683A4158), and nothing here says they derive from them. Nothing says
they do not, either, and a browser build here does not need them: **players
supply their own BIOS**, which stays in their browser. So until the
`emscripten` target gets its own file table, it does not build from this
tree as imported. The second commit makes it build (below).

`src/emscripten/game.bin` was imported. It is *Space Patrol*, licensed GPLv2+
by its authors (`game.cfg` says so), and its source is in `examples/spacepat/`.
The second commit removed it with the rest of `src/emscripten/`, because only
the embedding step used it.

## The browser build

```sh
cd src
make -f Makefile.emscripten_sdl2     # writes bin/jzintv.js and bin/jzintv.wasm
```

First built and booted locally with Emscripten 7.0.2 (Homebrew), in Chrome.
On a Homebrew install whose own Node is missing, set `EM_NODE_JS` to a
working `node`. Released builds come from CI instead, and each release's
`EMSCRIPTEN` file records the version that made it (`web-v1`: 7.0.3).

CI (`.github/workflows/web.yml`) builds it on every push to `master`. A tag
`web-v<n>` also publishes `jzintv.js`, `jzintv.wasm` and their hashes as a
release of that tag; that release is what intv serves, so the source of any
served build is this repository at the tag the page names.

**The page supplies every file.** Nothing is embedded: before the click that
starts the emulator, the page writes `exec.bin`, `grom.bin` and `game.bin`,
plus `game.cfg` if the game has one, to the root of Emscripten's filesystem,
using `Module.FS`. It holds back start-up with `addRunDependency` until they
are written. Both are exported for that purpose.

What the second commit changed in `src/jzintv_em.c` and its Makefile, and
why. These are the GPL's "prominent notices" of modification:

- **No embedded file table.** Upstream registered `web_files.c` as a virtual
  directory. That file was left out, so the registration and
  `src/emscripten/` are gone.
- **`-p /`**, because the compiled-in ROM path is that virtual directory.
- **`exec.bin` and `grom.bin`** in place of upstream's stand-in names, and
  **no `-s1`**, which turned on the ECS with a stand-in image. The ECS is
  emulated only when a game's `.cfg` asks for it, from the player's own
  `/ecs.bin`.
- **Click handlers on `#canvas`.** Upstream passed `0`, which current
  Emscripten reads as a CSS selector and throws on, before `main` returns.
- **No WebAudio unlock on click.** Upstream's called the SDL1 library's `SDL`
  object, which an SDL2 build does not define. SDL2's port resumes its own
  audio context on the first click or key.
- **`FORCE_FILESYSTEM` and the exported runtime methods** at link, for the
  page's use above.
- **A JLP save file when the page asks for one** (`web-v6`). If the page has
  written `/save.jlp` before the click, the emulator starts with
  `--jlp-savegame=/save.jlp`, so a JLP game's flash writes land in that file
  and the page can keep it, in IndexedDB, between visits. The flag also
  turns JLP on, so without the file the arguments are exactly as before.
- **Key bindings when the page asks for them** (`web-v7`). If the page has
  written `/hack.kbd` before the click, the emulator starts with
  `--kbdhackfile=/hack.kbd`, whose bindings add to the defaults: the `intv`
  player uses it to give the ECS's controllers 3 and 4, which jzIntv binds
  to nothing by default, keys of their own. An ECS game also needs
  `/ecs.bin`, which the page writes beside the EXEC and GROM, and which
  jzIntv already reads from `-p /` when the game's `.cfg` asks for the ECS.
- **The assembler and IntyBASIC for the browser** (`web-v8`).
  `src/Makefile.emscripten_tools` builds as1600, from this repository, and
  IntyBASIC 1.5.1, nanochess's BSD-2 compiler, from its release tarball
  (held to a SHA-256 in `web.yml`), as ES modules with an in-memory
  filesystem and `callMain`, so the `intv` editor can compile a program in
  the page. Run in Node on the `intv` engines, both wrote byte for byte the
  `.bin` and `.cfg` the native tools write. IntyBASIC is not part of jzIntv
  and keeps its own licence (`LICENSE` in its tarball); the release carries
  it here only because this is where the browser builds are made.

**What this has been checked against, and what it has not.** One homebrew
game, built by the `intv` toolchain, booted to its title screen in Chrome,
then took a held key as a button and the arrow keys as the disc. Nobody has
listened to its sound in the browser, tried another browser, or played a
commercial game in it. A key that automation pressed and released at once
did not register; held for 200 ms, it did.

**No BIOS image will ever be committed here.** EXEC, GROM, ECS and
Intellivoice ROMs are Mattel's.

## Other people's material in `doc/`

`doc/` carries reference documents and images as upstream ships them, among
them the Intellicart manual, CP1610 and SP0256 references and *De Re
Intellivision*. Each keeps its own authors' copyright. The GPL covers
jzIntv's code, not these documents.
