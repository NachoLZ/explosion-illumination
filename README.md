# Explosion Illumination

A mod for PengVIn (`rad:z2K8fticzSEZb5PF9YDFk2GHY3V3b`) that makes explosions and fire light up what is around them.

- **Explosions:** a warm flash that fades in a couple of seconds.
- **Fires:** a flickering light on burning vehicles and areas.
- **Cutscenes:** left alone unless you turn on *Also in cutscenes*.

**Early version.** The lights show in the title; detection of real explosions and fires has only been tested in a simulated host so far. Please report what you see.

## Install

1. In the PengVIn launcher, open **Mods** and add this repository's link as a source.
2. Install **Explosion Illumination** and switch it on.
3. Start the title.

Building needs Rust and a C++ compiler (`g++`).

## Settings

In **Pause → Settings → PengVIn → Mods**, applied live:

| Setting | Default | What it does |
| --- | --- | --- |
| Explosion Illumination | On | The whole mod |
| Explosions | On | Flash on every explosion |
| Fires | On | Light on burning things |
| Also in cutscenes | Off | Keep the lights in cutscenes |
| Intensity | x1 | Raise it if the light is hard to see |
| Max distance | 120 m | How far from the camera fires are lit |
| Test light | | Shows an explosion and then fire light ahead of you |

## Known limits

- The lights cast no shadows, so they can pass through walls.
- At most 10 lights at once.
- An explosion without fire may also flash orange. Its type number is in the mod's log: please report it.
- Made for title build 1.0.2.1. On another build only the closest fire is lit.

The mod only reads title memory. It does not touch saves or the title's settings.

## Licence

MIT. `include/` holds PengVIn's mod headers, also MIT, © 2026 PengVIn contributors.
