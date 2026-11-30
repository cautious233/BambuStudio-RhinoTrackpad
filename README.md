![image](https://user-images.githubusercontent.com/106916061/179006347-497d24c0-9bd6-45b7-8c49-d5cc8ecfe5d7.png)
# Rhino-style trackpad navigation for Bambu Studio on macOS

Community build based on Bambu Studio **2.9.2.62**. [Download the macOS build](https://github.com/cautious233/BambuStudio-RhinoTrackpad/releases). The feature is enabled by default. Toggle it under **Preferences → 3D Settings → Mouse Settings → Rhino-style trackpad navigation**.

| In the Prepare or Preview viewport | Gesture |
| --- | --- |
| Orbit around the current rotation center | Slide two fingers |
| Pan | Shift + two-finger slide |
| Pan in a standard axis-aligned orthographic view | Slide two fingers |
| Zoom | Pinch or spread |

Ordinary mouse buttons and the scroll wheel use Studio’s usual controls. The app detects trackpad contact per gesture using AppKit. Precise scrolling devices that do not report trackpad contact use the stock mapping. Camera motion stops when the fingers lift. The feature uses the existing Bambu Studio preferences and recent-projects directory.

**中文**　默认启用。可在「偏好设置 → 3D 设置 → 鼠标设置」中切换「Rhino 风格触控板导航」。准备和预览视图中双指滑动环绕模型，按住 Shift 平移，捏合缩放。在标准正交视图中，双指滑动平移。捏合后可直接双指滑动，鼠标也可随时接着使用。

The downloadable build targets Apple Silicon and macOS 13 or later. Quit Bambu Studio after saving open projects, then copy the app from the disk image to Applications. The community build is ad-hoc signed. macOS may ask you to approve it under Privacy & Security. Recent projects, personal presets and preferences use the existing Bambu Studio data directory.

To build from source on an Apple Silicon Mac, install the tools in the [upstream macOS guide](doc/How%20to%20build%20-%20Mac%20OS.md), then run these commands from the repository root.

```sh
./BuildMac.sh -d -a arm64 -t 13.0
./BuildMac.sh -s -a arm64 -t 13.0
clang++ -std=c++17 tests/macos/trackpad_sequence.mm -framework AppKit -o /tmp/trackpad-sequence
/tmp/trackpad-sequence
```

# BambuStudio
Bambu Studio is a cutting-edge, feature-rich slicing software.  
It contains project-based workflows, systematically optimized slicing algorithms, and an easy-to-use graphic interface, bringing users an incredibly smooth printing experience.

Prebuilt Windows, macOS 64-bit and Linux releases are available through the [github releases page](https://github.com/bambulab/BambuStudio/releases/).

Bambu Studio is based on [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) by Prusa Research, which is from [Slic3r](https://github.com/Slic3r/Slic3r) by Alessandro Ranellucci and the RepRap community.

See the [wiki](https://github.com/bambulab/BambuStudio/wiki) and the [documentation directory](https://github.com/bambulab/BambuStudio/tree/master/doc) for more information.

# What are Bambu Studio's main features?
Key features are:
- Basic slicing features & GCode viewer
- Multiple plates management
- Remote control & monitoring
- Auto-arrange objects
- Auto-orient objects
- Hybrid/Tree/Normal support types, Customized support
- multi-material printing and rich painting tools
- multi-platform (Win/Mac/Linux) support
- Global/Object/Part level slicing parameters

Other major features are:
- Advanced cooling logic controlling fan speed and dynamic print speed
- Auto brim according to mechanical analysis
- Support arc path(G2/G3)
- Support STEP format
- Assembly & explosion view
- Flushing transition-filament into infill/object during filament change

# How to compile
Following platforms are currently supported to compile:
- Windows 64-bit, [Compile Guide](https://github.com/bambulab/BambuStudio/wiki/Windows-Compile-Guide)
- Mac 64-bit, [Compile Guide](https://github.com/bambulab/BambuStudio/wiki/Mac-Compile-Guide)
- Linux, [Compile Guide](https://github.com/bambulab/BambuStudio/wiki/Linux-Compile-Guide)
  - currently we only provide linux appimages on [github releases](https://github.com/bambulab/BambuStudio/releases) for Ubuntu/Fedora, and a [flathub version](https://flathub.org/apps/com.bambulab.BambuStudio) can be used for all the linux platforms

# Report issue
You can add an issue to the [github tracker](https://github.com/bambulab/BambuStudio/issues) if **it isn't already present.**

# License
Bambu Studio is licensed under the GNU Affero General Public License, version 3. Bambu Studio is based on PrusaSlicer by PrusaResearch.

PrusaSlicer is licensed under the GNU Affero General Public License, version 3. PrusaSlicer is owned by Prusa Research. PrusaSlicer is originally based on Slic3r by Alessandro Ranellucci.

Slic3r is licensed under the GNU Affero General Public License, version 3. Slic3r was created by Alessandro Ranellucci with the help of many other contributors.

The GNU Affero General Public License, version 3 ensures that if you use any part of this software in any way (even behind a web server), your software must be released under the same license.

The bambu networking plugin is based on non-free libraries. It is optional to the Bambu Studio and provides extended networking functionalities for users.
By default, after installing Bambu Studio without the networking plugin, you can initiate printing through the SD card after slicing is completed.

