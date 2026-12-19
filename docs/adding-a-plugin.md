# Adding a plug-in

A plug-in is a folder `plugins/<id>/` with a `plugin.json`. Nothing else has to be edited: the root
`CMakeLists.txt` builds every folder that has a `plugin.json`, `tools/package.py` makes its installer (and adds it
to the general installer), and the CI publishes its releases.

## 1. Create the folder

```
plugins/myplugin/
  plugin.json
  CMakeLists.txt
  README.md
  Source/            PluginProcessor, PluginEditor, ...
  Source/GUI/Theme.h        required by the shared code (see below)
  Source/GUI/PresetBar.h    required by the shared code: defines IconButton
  tests/DspTests.cpp        optional
```

Easiest start: copy `plugins/goldrack` and rename.

## 2. plugin.json

```json
{
  "id": "myplugin",
  "name": "My Plugin",
  "version": "0.1.0",
  "description": "One sentence, shown in the installers and the release notes.",
  "cmakeTarget": "MyPlugin",
  "product": "My Plugin",
  "bundleId": "com.bagareal.myplugin",
  "manufacturerCode": "Bgrl",
  "pluginCode": "MyP1",
  "windowsAppId": "{NEW-GUID}",
  "installerPrefix": "MyPlugin",
  "linuxCommand": "myplugin"
}
```

| Field | Notes |
| --- | --- |
| `id` | Same as the folder name, lower case, no spaces. Release tags are `<id>-v<version>`. |
| `version` | `major.minor.patch`. The only place with the version: CMake, the update check, the installers and the releases read it. |
| `cmakeTarget` | Target name in CMake (the `juce_add_plugin` name). |
| `product` | File name of the plug-in: `<product>.vst3`, `<product>.component`, `<product>.app`, `<product>.exe`. |
| `bundleId` | macOS identifier. Never change it after the first release. |
| `pluginCode` | Exactly 4 characters, unique among your plug-ins. Changing it makes DAWs see a different plug-in. |
| `windowsAppId` | A new GUID (`python3 -c "import uuid; print('{' + str(uuid.uuid4()).upper() + '}')"`). Never change it after the first release: it lets a new installer update the old one. |
| `installerPrefix` | Start of the installer file names: `<prefix>-<version>-macos.pkg`. |
| `linuxCommand` | Name of the standalone command in `~/.local/bin`. |

## 3. CMakeLists.txt

```cmake
bagareal_plugin_info(MYPLUGIN)          # reads plugin.json into MYPLUGIN_VERSION, MYPLUGIN_PRODUCT, ...

if(APPLE)
    set(MYPLUGIN_FORMATS AU VST3 Standalone)
else()
    set(MYPLUGIN_FORMATS VST3 Standalone)
endif()
if(WIN32)
    set(MYPLUGIN_COPY_PLUGIN FALSE)     # the Windows installer copies the VST3 (needs administrator rights)
else()
    set(MYPLUGIN_COPY_PLUGIN TRUE)
endif()

juce_add_plugin(MyPlugin
    VERSION ${MYPLUGIN_VERSION}
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "${MYPLUGIN_PRODUCT}"
    BUNDLE_ID "${MYPLUGIN_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE ${MYPLUGIN_MANUFACTURER_CODE}
    PLUGIN_CODE ${MYPLUGIN_PLUGIN_CODE}
    FORMATS ${MYPLUGIN_FORMATS}
    IS_SYNTH FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD ${MYPLUGIN_COPY_PLUGIN})

target_sources(MyPlugin PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

bagareal_plugin_common(MyPlugin MYPLUGIN)                       # shared code, include paths, definitions, JUCE modules
bagareal_plugin_tests(MyPlugin MYPLUGIN ${CMAKE_CURRENT_SOURCE_DIR}/tests/DspTests.cpp)   # optional
```

## 4. Shared code (update button, dialogs)

`shared/src` has the update check (`Updater`), the in-window `Dialog` and the version button (`UpdateButton`).
They are compiled into each plug-in. To use them the plug-in provides:

- `Source/GUI/Theme.h` with `namespace theme { background, panel, panelEdge, text, textDim, dynamic, font(size, bold) }`.
- `Source/GUI/PresetBar.h` that defines `IconButton` (the dialog buttons use it).

Add the button to the editor with `#include "UpdateButton.h"` and an `UpdateButton` member (see `PluginEditor` of
Air EQ or goldRack). It finds new versions of the plug-in by itself: it reads the releases of this repository
whose tag starts with `<id>-v`.

## 5. Check and publish

```bash
python tools/plugins.py list                       # your plug-in must appear here
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure
```

Push to `main`. The CI builds, tests and publishes the release `<id>-v<version>` and updates the
**Installer for all plug-ins** release, which now lists the new plug-in.

To publish an update later: change `version` in `plugin.json`, push.
