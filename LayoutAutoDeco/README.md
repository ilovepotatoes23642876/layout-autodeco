# Layout Generator & Auto Deco (Geode mod)

A Geode mod for Geometry Dash (Windows, GD 2.2091, Geode v6.0.0).
In the editor, press **Esc** and you'll see two new buttons at the top:

- **Gen Layout** asks which game mode, difficulty, length and speed you want, then builds a playable layout.
- **Auto Deco** asks for a theme (type anything, e.g. `lava`, `icy cave`, `pink neon city`) and decorates the level to match: colors, glow, decoration on blocks, floating and background decoration.

Both are undoable with the editor's undo button. Running Auto Deco again swaps in a new deco.

---

## Get the `.geode` file

### Option A: let GitHub build it (no programs to install)

1. Make a free account on github.com, then click **New repository**. Give it any name and click **Create repository**.
2. Click **uploading an existing file** and drag in **everything inside this folder**, including the `.github` folder. Click **Commit changes**.
   - If the `.github` folder didn't upload, click **Add file → Create new file**, type `.github/workflows/build.yml` as the name, paste the contents of that file from this folder, and commit.
3. Open the **Actions** tab. "Build Geode Mod" starts by itself (or click it, then **Run workflow**). It takes about 5–10 minutes.
4. When it shows a green check, click the run and, under **Artifacts**, download **layout-autodeco-mod**. Unzip it to get `layoutgen.auto-deco.geode`.

### Option B: build it on your PC

1. Install **Visual Studio 2022 or newer** with "Desktop development with C++", plus **Git** and **CMake**.
2. Install the **Geode CLI** (see https://docs.geode-sdk.org, Getting Started), then run:
   ```
   geode sdk install
   geode sdk install-binaries
   ```
3. In this folder, run `geode build`. The `.geode` file ends up in the `build` folder.

## Install it

1. Copy `layoutgen.auto-deco.geode` into your GD mods folder. On Steam: right-click Geometry Dash, then **Manage → Browse local files**, then open `geode\mods`.
2. Restart Geometry Dash.
3. The **Node IDs** mod is recommended (most Geode users already have it), but it isn't required.

## Using it

- **Gen Layout**: pick your answers and press **Generate!** On an empty level the layout starts at the beginning. Otherwise it's added after your last object, unless you tick "Clear the level first". Leave the seed empty for a random layout, or type one to get the same layout again.
- **Auto Deco**: type a theme or pick a preset, choose how much deco, and press **Decorate!**
  - Presets: Classic, Neon, Lava, Ice, Forest, Space, Candy, Spooky, Desert, Ocean, Retro, Factory, Sky, Toxic, Gold, Monochrome. Lots of other words map to these, e.g. *volcano, winter, jungle, galaxy, halloween, underwater, synthwave, steampunk, heaven, slime, royal*.
  - Color words recolor the theme: `blue lava`, `purple forest`, `red and gold`.
  - `dark`, `bright`, `rainbow`, `minimal` and `lots` change the mood and the amount.
  - Text it doesn't recognise still gets its own palette, and the same text always gives the same palette.
- Generated layout objects are in **group 9996** and Auto Deco objects are in **group 9997**. Theme colors use channels **991–997** plus BG, ground, line and Obj.

## Good to know

- This targets **GD 2.2091 + Geode v6.0.0**. If you're on an older GD, change `"geode"` and `"gd"` in `mod.json` to match.
- The layouts follow GD's movement limits (jump distance per speed, tunnel sizes, portal funnels) and were checked by an automated playability test on thousands of generated levels. They haven't been playtested in-game, so you may need to tweak a jump here and there. That's normal for a generated layout.
- **The Geode Index (the in-game mod browser) doesn't accept mods that are mostly AI-generated.** You can build and use this mod yourself as much as you like, but it can't be published there unless you rewrite it yourself.

## Project layout

```
src/main.cpp              adds the two pause-menu buttons
src/ui/                   the question popups
src/EditorBridge.cpp      reads/writes editor objects and colors
src/core/LevelGen.cpp     the layout generator (plain C++)
src/core/Theme.cpp        theme text -> palette + decoration sets
src/core/AutoDeco.cpp     the decoration engine
tests/test_core.cpp       offline tests for the generator and deco engine
```
