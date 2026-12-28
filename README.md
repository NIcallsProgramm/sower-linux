# Sower for Linux

[Русская инструкция](README.ru.md) · [Build from source](#build-from-source) · [License](#license)

A native MIDI step sequencer for REAPER on Linux. Draw steps across tracks, adjust velocity, timing and gate length, and see the changes directly in your MIDI items. Sower uses REAPER's tempo map, playback position and undo history.

![Sower docked next to the mixer in REAPER, using the FL Studio theme](Docker.png)

## Install

Tested on **REAPER 7.86 for Linux x86-64** on CachyOS with GTK 3 and X11. Requires REAPER 7.82 or later with GTK integration. No Wine required.

1. Get `reaper_sower.so` from the [releases page](https://github.com/NIcallsProgramm/sower-linux/releases) or build it below.
2. In REAPER, choose **Options → Show REAPER resource path in explorer/finder**. Quit REAPER.
3. Copy the library into **UserPlugins** in that directory, usually `~/.config/REAPER/UserPlugins/`. Back up any earlier version first.
4. Restart REAPER and choose **Extensions → Sower**. To assign a shortcut, search for **Sower** in the Actions list.

To uninstall, close REAPER and remove `reaper_sower.so` from UserPlugins.

## Try it

Select an instrument track. Open **multi → Add channel…** to choose a track, MIDI channel and pitch. **Add selected tracks** creates one row per selected track. **Switch to single-track mode** shows all 128 pitches of one track.

| Control | Action |
| --- | --- |
| Left click or drag | Draw or erase steps |
| Right click a step | Edit velocity, offset, length and mute |
| Middle click a step | Audition through the track's FX |
| Row selector | Select a row, click again for all, Shift-click to toggle another |
| Bar chart | Show note controls. Right-click the panel to choose a parameter |
| Left / right arrows, Space | Change pages, start or stop playback |
| Ctrl + wheel | Change grid resolution from 1/4 up to 1/128, subject to the limit in Options |
| Ctrl + C / X / V, Delete | Copy, cut, paste or remove notes on selected rows |
| Ctrl + Z / Y | Undo or redo in REAPER |
| ƒ | Quantize, swing, align or randomize the selected rows |

The view menu next to the bar number offers 1, 2 or 4 bars and triplets. The circular arrow follows playback. The button next to the resolution switches between creating an item and extending the preceding one.

**Sower edits the active MIDI take directly.** Try it on a copy of a project first. Edits to the first iteration of a loop affect its repeats. Later iterations are view-only. Pooled items keep REAPER's shared editing behaviour. If several notes fall on one step, increase the resolution to see more detail.

## Docking and themes

Click the rightmost toolbar button to switch between a floating window and a REAPER Docker tab. Drag the tab to move it. If the panel is shallow, drag its divider to reveal more rows and the note controls. Both docking and show/hide are available as REAPER actions.

Click the four coloured dots next to the gear to switch themes. The theme and docking preference are remembered across sessions. Channel assignments are saved with the project.

| [Classic](Sower.png) | [FL Studio](themes/FL-Studio.png) |
| --- | --- |
| ![Classic](Sower.png) | ![FL Studio](themes/FL-Studio.png) |
| **Aurora** | **Carbon** |
| ![Aurora](themes/Aurora.png) | ![Carbon](themes/Carbon.png) |

<details>
<summary>Porcelain · light theme</summary>

![Porcelain](themes/Porcelain.png)

</details>

## Build from source

Install a C++17 compiler, GNU Make, pkg-config and GTK 3 development headers. On Debian/Ubuntu the packages are `build-essential pkg-config libgtk-3-dev`. On Arch Linux use `gcc make pkgconf gtk3`.

```sh
make -C src
```

The output is `src/reaper_sower.so`. All required REAPER declarations are included. If the prebuilt library fails to load on your distribution, try the local build.

## License

Original code is available under the [BSD Zero Clause license](LICENSE) (0BSD). The adapted REAPER SDK declarations in [src/reaper_api.h](src/reaper_api.h) retain the Cockos license. See [third-party notices](NOTICE.md).

This independent implementation was informed by the [archived Sower manual](https://github.com/GavinRay97/reaper-sower-archive) and the [REAPER Extensions SDK](https://www.reaper.fm/sdk/plugin/plugin.php). The original Windows installer and its assets are not distributed here. This project is unaffiliated with the original Sower developers, Cockos and Image-Line.
