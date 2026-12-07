# Kdenlive with a D-Bus scripting API

This branch is Kdenlive 26.12 with a scripting interface on D-Bus and a set of extra effects, transitions and title templates. Everything after the line below is the upstream README. Upstream Kdenlive is developed on [KDE Invent](https://invent.kde.org/multimedia/kdenlive); report problems with the parts listed here to this fork, not to KDE.

## What the fork adds

- **Scripting API over D-Bus** (`src/scripting/`). Kdenlive registers a `ScriptApi` object at `/MainWindow` with the interface `org.kde.kdenlive.scripting`, on the service `org.kde.kdenlive-<pid>`. About 200 calls cover projects, the bin, the timeline, effects and keyframes, mixes and compositions, titles, subtitles, markers, rendering and parts of the UI. Most calls that change the project make an undo step, as the same edit made in the UI does; the live gate (see Testing) names the calls it checks. `scriptBatch` runs a JSON list of calls in one round trip, as one undo step when it has a label. `scriptGetVersion` returns the Kdenlive, MLT and Qt versions and the version of the call contract (`scripting`).
- **Shader effects** (`data/effects/placebo/`). 42 effects written as libplacebo shaders, with parameters named after their After Effects counterparts, and the generic `placebo_shader` and `placebo_render`. `SHADER_JSON_GUIDE.md` in that folder describes the format. Shader effects from `gen_*.json` files in the user's effects folder load too, and reload without a restart.
- **After Effects preset import** (`src/effects/aepparser.*`, `src/effects/aepmapper.*`), through the script call `scriptImportAepPreset` only. It reads the effect parameters of an `.aep` file, maps them onto the shader effects and writes them as an effect group into the user's effects folder; `src/effects/ae_effects_registry.json` gives the status of each effect.
- **Map clip** (`data/effects/mapclip.xml`, `data/generators/mapclip.xml`): an effect and a generator that draw an animated map.
- **Other assets**: a `posterize_time` effect, nine transitions of the `kdenlive` MLT module (calculations, CC glass, CC image wipe, compound arithmetic, compound blur, difference matte, displacement map, set matte, texturize) and 14 title templates in `data/titles/`.

The shader effects, the map clip, the nine transitions and `posterize_time` need the modules of the MLT fork (see Building).

## Testing

The tests of the scripting API are in `mcp-kdenlive` (see Companion repositories). Its unit tests run against a model of Kdenlive. Its live gate, `scripts/live_all.py`, runs the live scripts against a running Kdenlive built from this branch, each in a new scratch project. For each changing call it covers, it checks one undo step, that undo gives the old value back and redo the new one; it reads the values back through the API and, for the UI calls, from Kdenlive's own panels; it renders through Kdenlive's job queue and compares the frames with a melt render of the same edit. `LIVE_TEST.md` in that repository lists what each step checks.

## Not ported from the earlier line

The fork was first made on an earlier Kdenlive. That line is on `master`, at commit `e068987` below the merge of this branch. These parts of it are not on 26.12:

- expressions on effect parameters, the expression editor and its templates. The expression engine itself is in `src/expressions/`, on quickjs-ng (a copy in `src/expressions/quickjs/`), and has its own test (`tests/expressiontest.cpp`); nothing in Kdenlive uses it yet;
- the shader editor in the effect panel, and the parameters it reads from the shader source (`shadereditorwidget`, `shaderparamparser`);
- the roto brush: brush strokes, live preview and overlay modes for the object mask (automask);
- the map widget in the effect panel of the map clip, to drag and zoom the map (the map clip's parameters are set as numbers);
- the variable font axes in the Titler (weight, width, slant, optical size) and its filter of variable fonts;
- the menu entry that imports an After Effects preset (the script call `scriptImportAepPreset` does it).

## Building

Build it as upstream Kdenlive ([build instructions](dev-docs/build.md)), against the MLT fork: branch `upgrade/7.42` of [D-Ogi/mlt](https://github.com/D-Ogi/mlt). That branch is MLT 7.42 with the `placebo` module (libplacebo shaders), the `mapclip` module, the fork's transitions in the `kdenlive` module, `posterize_time`, and build fixes for MSVC.

- The scripting API is built when `KDENLIVE_SCRIPT_API` is on, which is the default. It turns `USE_DBUS` on, also when the build passes `-DUSE_DBUS=OFF` (Craft's Windows blueprint does).
- With [Craft](https://community.kde.org/Craft) on Windows, point the two blueprints at your checkouts in `etc/BlueprintSettings.ini`, then run `craft mlt` and `craft kdenlive`:

  ```ini
  [libs/mlt]
  srcDir = <path to the MLT fork>

  [kde/kdemultimedia/kdenlive]
  srcDir = <path to this checkout>
  ```

- To check the API, call it on the session bus: `qdbus org.kde.kdenlive-<pid> /MainWindow org.kde.kdenlive.scripting.scriptGetVersion`.

## Companion repositories

- [kdenlive-api](https://github.com/D-Ogi/kdenlive-api): a Python library over these D-Bus calls, laid out as the DaVinci Resolve scripting API (project manager, media pool, timeline, timeline items).
- [mcp-kdenlive](https://github.com/D-Ogi/mcp-kdenlive): an MCP server on top of kdenlive-api, with tools for editing, keyframes, rendering and frame previews, and the tests described above.

---

![](data/pics/kdenlive-logo.png)

# Kdenlive

Kdenlive is a powerful, free and open-source video editor that brings professional-grade video editing capabilities to everyone. Whether you're creating a simple family video or working on a complex project, Kdenlive provides the tools you need to bring your vision to life.

For more information about Kdenlive's features, tutorials, and community, please visit our [official website](https://kdenlive.org).

There you can also find downloads for both stable releases and experimental daily builds for Kdenlive.

## Contributing to Kdenlive

Kdenlive is a community-driven project, and we welcome contributions from everyone! There are many ways to contribute beyond coding:

- Help translate Kdenlive into your language
- Report and triage bugs
- Write documentation
- Create tutorials
- Help other users on forums and bug trackers

Visit [kdenlive.org](https://kdenlive.org) to learn more about non-code contributions.

## Developer Information

### Technology Stack

Kdenlive is written in C++ and is using these technologies and frameworks:

- **Core Framework**: MLT for video editing functionality
- **GUI Framework**: Qt and KDE Frameworks 6
- **Additional Libraries**: frei0r (video effects), LADSPA (audio effects)

### Getting Started

1. Check out our [build instructions](dev-docs/build.md) to set up your development environment
2. Familiarize yourself with the [architecture](dev-docs/architecture.md) and [coding guidelines](dev-docs/coding.md)
4. If the MLT library is new to you check out [MLT Introduction](dev-docs/mlt-intro.md)
3. Join our Matrix channel `#kdenlive-dev:kde.org` for developer discussions and support

### Contributing Code

Kdenlive's primary development happens on [KDE Invent](https://invent.kde.org/multimedia/kdenlive). While we maintain a GitHub mirror, all code contributions should be submitted through KDE's GitLab instance. For more information about KDE's development infrastructure, visit the [KDE GitLab documentation](https://community.kde.org/Infrastructure/GitLab).

### Finding Things to Work On

- Browse open issues on [KDE Invent](https://invent.kde.org/multimedia/kdenlive/-/issues), for example those labeled with [First Task](https://invent.kde.org/multimedia/kdenlive/-/issues?label_name%5B%5D=First%20Task)
- Check the [KDE Bug Tracker](https://bugs.kde.org) for reported issues
- Look for issues tagged with "good first issue" or "help wanted"

Need help getting started? Join our Matrix channel `#kdenlive-dev:kde.org` - our community is friendly and always ready to help new contributors!

Please get in touch with us before working on a task, either by commenting in the issue or through our Matrix channel.
