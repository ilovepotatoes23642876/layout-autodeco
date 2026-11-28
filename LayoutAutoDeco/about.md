# Layout Generator & Auto Deco

Two new buttons at the top of the **editor pause menu** (press **Esc** in the editor):

## Gen Layout
Answer a few questions and get a playable layout:

- **Game mode**: Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing, or Mixed (switches modes with portals)
- **Difficulty**: Easy to Demon (spacing, spike rows, tunnel sizes, orb jumps)
- **Length**: Tiny to XL
- **Speed**: 0.5x to 4x (jumps and spacing are scaled to the speed)
- **Seed** (optional): the same seed gives the same layout

On an empty level the layout starts at the beginning. Otherwise it's added after your last object, unless you tick "Clear the level first". Everything can be undone with the editor's undo button.

## Auto Deco
Type **any theme**, like `lava`, `icy cave`, `pink neon city`, `spooky castle` or `toxic swamp`, and the level gets:

- theme colors for the background, ground, lines, blocks and spikes
- glow around block edges
- decoration on top of blocks and on the ground, things hanging under ceilings, floating decoration and big background shapes

Color words change the palette (`blue lava`, `purple forest`), and words like `dark`, `bright`, `rainbow`, `minimal` or `lots` change the look too. Text it doesn't recognise still gets its own matching palette.

Running Auto Deco again replaces the previous Auto Deco, so you can try themes until you like one.

**Tip:** generated layout objects are in group **9996** and Auto Deco objects are in group **9997**, so you can select them by group to tweak them.
