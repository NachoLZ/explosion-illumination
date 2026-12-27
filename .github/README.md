# Explosion Illumination

A mod for PengVIn (`rad:z2K8fticzSEZb5PF9YDFk2GHY3V3b`) that makes explosions and fire light up what is around them.

- **Explosions:** a warm flash on the ground, walls and vehicles nearby, gone in about two seconds.
- **Fires:** a faint flicker around burning things, soft enough to keep the original look of the flames.
- **Cutscenes:** left alone unless you turn on *Also in cutscenes*.

## Install

You need PengVIn, plus Rust and a C++ compiler, because PengVIn builds the mod on your computer:

- Arch, CachyOS: `sudo pacman -S --needed rustup gcc` and then `rustup default stable`
- Ubuntu, Debian: `sudo apt install g++ curl` and then Rust from <https://rustup.rs>

Then, with the title closed:

1. Open the PengVIn launcher and go to **Mods → Browse → Sources**.
2. In **Source link**, paste `https://github.com/NachoLZ/explosion-illumination` and press **Add**, then **Done**.
3. Find **Explosion Illumination** in the list and install it.
4. In **Mods → Installed**, switch it on.
5. Start the title.

To check that it works, open **Pause → Settings → PengVIn → Mods → Explosion Illumination**, press **Test light** and go back to the title within 4 seconds.

### Install by hand

```
git clone https://github.com/NachoLZ/explosion-illumination
cd explosion-illumination
./build.sh
```

This builds the mod and copies it into `~/.local/share/PengVIn/mods`. Switch it on in the launcher.

### Uninstall

Remove it in **Mods → Installed**, or delete `~/.local/share/PengVIn/mods/explosion-illumination`.

## Settings

In **Pause → Settings → PengVIn → Mods → Explosion Illumination**, applied live:

| Setting | Default | What it does |
| --- | --- | --- |
| Explosion Illumination | On | The whole mod |
| Fires | On | A faint light around burning things |
| Also in cutscenes | Off | Keep the lights in cutscenes |
| Intensity | x1 | Strength of all the lights |
| Max distance | 120 m | How far from the camera things are lit |
| Test light | | Shows an explosion's light ahead of you |

## Known limits

- The lights cast no shadows, so they can pass through walls.
- At most 10 explosions and fires are lit at once.
- An explosion without fire may also flash orange. Its type number is in the mod's log: please report it.
- Made for title build 1.0.2.1. On another build only the closest fire is lit.

The only title memory it writes is a flag on its own lights, which last one frame. It does not touch saves or the title's settings.

## License

MIT, by NachoLZ.
